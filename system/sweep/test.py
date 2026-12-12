"""Exercise the shipped Sweep CMD against disposable emu2 drives."""

import fcntl
import os
from pathlib import Path
import pty
import select
import subprocess
import tempfile
import termios
import tty
import time

CMD = Path(__file__).with_name("sweep.cmd").resolve()


def attach_console():
    # emu2 opens /dev/tty for keyboard input.
    os.setsid()
    fcntl.ioctl(0, termios.TIOCSCTTY, 0)


def session(root, commands, pattern="*.DAT", during_copy=None):
    """Send commands once Sweep has listed the drive and displayed its prompt."""
    env = dict(
        os.environ,
        EMU2_DEFAULT_DRIVE="A:",
        EMU2_DRIVE_A=str(root / "a"),
        EMU2_DRIVE_B=str(root / "b"),
    )
    master, slave = pty.openpty()
    try:
        tty.setraw(slave)
        # A CP/M keyboard poll must return immediately on an idle terminal.
        attrs = termios.tcgetattr(slave)
        attrs[6][termios.VMIN] = 0
        termios.tcsetattr(slave, termios.TCSANOW, attrs)
        with subprocess.Popen(
            ["emu2", str(CMD), pattern],
            cwd=root / "a",
            env=env,
            stdin=slave,
            preexec_fn=attach_console,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        ) as proc:
            try:
                prefix = bytearray()
                deadline = time.monotonic() + 8
                while not prefix.endswith(b" >"):
                    wait = max(0, deadline - time.monotonic())
                    assert select.select([proc.stdout], [], [], wait)[0], ("Sweep prompt", prefix[-160:])
                    chunk = os.read(proc.stdout.fileno(), 8192)
                    assert chunk, ("Sweep exited before its prompt", prefix[-160:])
                    prefix.extend(chunk)
                os.write(master, commands.replace("\n", "\r").encode("ascii"))
                if during_copy:
                    # A temporary on B means Sweep has already measured and
                    # opened A. Never let a late callback count as a pass.
                    deadline = time.monotonic() + 8
                    while not any(
                        f.suffix.upper() == ".TMP" for f in (root / "b").iterdir()
                    ):
                        assert proc.poll() is None and time.monotonic() < deadline
                        time.sleep(0.001)
                    during_copy()
                output, err = proc.communicate(timeout=15)
                assert proc.returncode == 0, err
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
    finally:
        os.close(master)
        os.close(slave)
    return (prefix + output).decode("latin1")


def contents(directory):
    return {f.name.upper(): f.read_bytes() for f in directory.iterdir()}


with tempfile.TemporaryDirectory(prefix="sweep-emu2-") as directory:
    root = Path(directory)
    source, dest = root / "a", root / "b"
    source.mkdir()
    dest.mkdir()
    sample = bytes(range(256)) * 6
    (source / "A.DAT").write_bytes(sample)
    (source / "B.DAT").write_bytes(b"")
    original = contents(source)

    out = session(root, "ttmb:\nx")
    assert "2 of 2 tagged files copied" in out, out
    assert contents(source) == contents(dest) == original
    print("PASS tagged copy, empty file and multi-buffer binary file")

    (dest / "A.DAT").write_bytes(b"keep")
    out = session(root, "cb:\nnx")
    assert "Replace" in out and contents(dest)["A.DAT"] == b"keep", out
    out = session(root, "cb:\nyx")
    assert "Verified" in out and contents(dest) == original, out
    print("PASS declined and confirmed replacement")

    out = session(root, "rb.dat\nrz.dat\ndndyx")
    assert "Rename failed" in out and "Delete 0/A:Z.DAT?" in out, out
    assert contents(source) == {"B.DAT": b""} and contents(dest) == original
    print("PASS rename collision, rename, declined and confirmed deletion")

    out = session(root, "snB:\ngz.dat\nx", "*.XYZ")
    # emu2 has no usable free-space service. Native PCE tests cover the count.
    assert (
        "A0: (no match) >" in out and "Free space unavailable" in out
    ), out
    assert "B0: A.DAT" in out and "Go to mask: z.dat\r\nNo match" in out, out
    print("PASS empty mask, free space and directory change")

    for i in range(1200):
        (source / f"F{i:07}.TXT").touch()
    out = session(root, "x", "F0000000.TXT")
    assert "A0: F0000000.TXT" in out, out
    print("PASS exact match in a 1,200-file directory")

    changing = source / "CHANGE.DAT"
    changing.write_bytes(bytes(range(256)) * 1024)
    previous = b"previous destination"
    (dest / changing.name).write_bytes(previous)

    def append_record():
        with changing.open("ab") as stream:
            stream.write(b"G" * 128)

    out = session(root, "cb:\nyx", changing.name, during_copy=append_record)
    assert "Source changed or became unreadable" in out and "Verified" not in out, out
    assert contents(dest) == dict(original, **{"CHANGE.DAT": previous})
    print("PASS source growth leaves the previous destination intact")

    def replace_in_place():
        with changing.open("r+b") as stream:
            stream.write(b"Revised at the same size")

    out = session(root, "cb:\nyx", changing.name, during_copy=replace_in_place)
    assert "Source changed or became unreadable" in out, out
    assert contents(dest) == dict(original, **{"CHANGE.DAT": previous})
    print("PASS same-length source edit is detected by the CRC recheck")

    def rewrite_destination():
        (dest / changing.name).write_bytes(b"other writer")

    out = session(root, "cb:\nyx", changing.name, during_copy=rewrite_destination)
    assert "Destination changed or unavailable" in out, out
    assert (dest / changing.name).read_bytes() == b"other writer"
    retained = [f for f in dest.iterdir() if f.suffix.upper() == ".TMP"]
    assert len(retained) == 1 and retained[0].name.upper() in out, out
    assert retained[0].read_bytes() == changing.read_bytes()
    print(
        "PASS destination conflict restores the other writer and names the verified copy"
    )

    # A nonempty backup means Sweep has finished reading both the source and
    # the staging file and is checking the old destination it moved aside.
    # Change the staged bytes in that window, without changing their length.
    for path in retained:
        path.unlink()
    staging_source = source / "STAGE.DAT"
    staging_source.write_bytes(bytes(range(256)) * 128)
    old_target = dest / staging_source.name
    old_contents = b"previous" * 4096
    old_target.write_bytes(old_contents)

    def alter_staged_copy():
        staged = next(f for f in dest.iterdir() if f.suffix.upper() == ".TMP")
        deadline = time.monotonic() + 8
        while old_target.exists():
            assert time.monotonic() < deadline, "Destination was never moved aside"
            time.sleep(0.001)
        with staged.open("r+b") as stream:
            stream.write(b"CHANGED!")

    out = session(root, "cb:\nyx", staging_source.name, during_copy=alter_staged_copy)
    assert "Copy or verification failed" in out and "Verified" not in out, out
    assert contents(dest)[staging_source.name] == old_contents
    retained = [f for f in dest.iterdir() if f.suffix.upper() == ".TMP"]
    assert len(retained) == 1 and retained[0].name.upper() in out, out
    assert retained[0].read_bytes() == b"CHANGED!" + staging_source.read_bytes()[8:]
    print("PASS altered staging file is retained and the original destination restored")
