"""Exercise the shipped CMD in a disposable CP/M drive."""

from pathlib import Path
import re
import fcntl
import os
import pty
import subprocess
import select
import time
import termios
import tty
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from vt52 import screens

cmd = Path(__file__).resolve().with_name("outline.cmd")


def read_until(proc, marker):
    output = bytearray()
    deadline = time.monotonic() + 10
    while not re.search(marker, output):
        wait = max(0, deadline - time.monotonic())
        assert select.select([proc.stdout], [], [], wait)[0], (marker, output[-200:])
        chunk = os.read(proc.stdout.fileno(), 8192)
        assert chunk, ("guest exited before", marker, output[-200:])
        output.extend(chunk)
    return bytes(output)


def attach_keyboard():
    # emu2 opens /dev/tty for keyboard input, including scripted keystrokes.
    os.setsid()
    fcntl.ioctl(0, termios.TIOCSCTTY, 0)


READY = b"Ready\x1bbG\x1bc@\x1b[em]"


def run(folder, commands, *args, after_load=None, steps=()):
    master, slave = pty.openpty()
    try:
        tty.setraw(slave)
        # Match the guest console's no-key poll even before emu2 sets raw mode.
        attrs = termios.tcgetattr(slave)
        attrs[6][termios.VMIN] = 0
        termios.tcsetattr(slave, termios.TCSANOW, attrs)
        with subprocess.Popen(
            ["emu2", str(cmd), *args], cwd=folder, stdin=slave,
            preexec_fn=attach_keyboard, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        ) as proc:
            try:
                output = read_until(proc, READY)
                if after_load:
                    after_load()
                # Wait for the specified screen transition between distinct keypresses.
                for keys, marker in steps:
                    os.write(master, keys.replace("\n", "\r").encode())
                    output += read_until(proc, marker)
                os.write(master, commands.replace("\n", "\r").encode())
                tail, err = proc.communicate(timeout=20)
                assert proc.returncode == 0, err
                return output + tail
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
    finally:
        os.close(slave)
        os.close(master)


def ready_screens(output):
    return [screen for screen in screens(output) if screen.text[23] == "Ready"]


def contents(path):
    return path.read_bytes().split(b"\x1a", 1)[0]


def native(*records):
    return ("\r\n".join(("OUTLINE 1", *records, "END", ""))).encode()


def check_round_trip(root):
    # Three heading levels, plus a note. Collapse Research before moving
    # it below Draft. The disk file, reopened screen and export must agree.
    keys = "hPlan\naResearch\naBooks\nnRead this\nkk hDraft\nkdsPLAN.OTL\nq"
    output = run(root, keys)
    assert b"Saved" in output
    expected = native("H0 Plan", "H1 Draft", "C1 Research", "H2 Books", "N3 Read this")
    assert contents(root / "plan.otl") == expected
    output = run(root, "eALL.TXT\nwCOPY.OTL\nq", "PLAN.OTL")
    assert b"+ Research" in output and b"Books" not in output and b"Read this" not in output
    assert contents(root / "copy.otl") == expected
    assert contents(root / "all.txt") == (
        b"Plan\r\n  Draft\r\n  Research\r\n    Books\r\n      - Read this\r\n"
    )


def check_siblings(root):
    source = native("H0 Main", "C1 One", "N2 Keep", "H1 Two", "H1 Three", "H0 End")
    (root / "in.otl").write_bytes(source)
    run(root, "jpwUP.OTL\nq", "IN.OTL")
    assert contents(root / "up.otl") == native(
        "H0 Main", "H1 Two", "H1 Three", "C0 One", "N1 Keep", "H0 End")
    run(root, "jjtwDOWN.OTL\nq", "IN.OTL")
    assert contents(root / "down.otl") == native(
        "H0 Main", "H1 One", "N2 Keep", "H2 Two", "H1 Three", "H0 End")
    run(root, "jjucwCOPY.OTL\nq", "IN.OTL")
    assert contents(root / "copy.otl") == native(
        "H0 Main", "H1 Two", "H1 Two", "C1 One", "N2 Keep", "H1 Three", "H0 End")


def check_undo(root):
    original = native("H0 A", "C1 B", "N2 Words", "H1 C", "H0 D")
    (root / "in.otl").write_bytes(original)
    # A rejected indent after a move must not destroy the successful edit's undo.
    for i, edit in enumerate(("jd", "jjut", "jp", "jjt", "jc", "jxy", "j\n!\n", "hNew\n")):
        name = f"U{i}.OTL"
        output = run(root, edit + "zw" + name + "\nq", "IN.OTL")
        assert b"Nothing to undo" not in output
        assert contents(root / name.lower()) == original, edit
    run(root, "jxywDEL.OTL\nzswBACK.OTL\nq", "IN.OTL")
    assert contents(root / "del.otl") == original
    assert contents(root / "back.otl") == original
    run(root, "jxywGONE.OTL\nq", "IN.OTL")
    assert contents(root / "gone.otl") == native("H0 A", "H1 C", "H0 D")


def check_search(root):
    (root / "in.otl").write_bytes(native("C0 One", "C1 Two", "N2 Big Apple", "H0 Apple pie"))
    output = run(root, "fapple\nggfabsent\nwFOUND.OTL\nq", "IN.OTL")
    # Skip the opening screen, then check the result of each search command.
    results = [(s.text[21], s.text[22]) for s in ready_screens(output)][1:5]
    assert results == [("3 N  Big Apple", "Found - G for next"),
                       ("1 H  Apple pie", "Found - G for next"),
                       ("3 N  Big Apple", "Found - G for next"),
                       ("3 N  Big Apple", "No match")], results
    assert contents(root / "found.otl") == native("H0 One", "H1 Two", "N2 Big Apple", "H0 Apple pie")


def check_limits(root):
    rows = [f"H0 Line {i}" for i in range(200)]
    rows[0] = "H0 " + "x" * 70
    (root / "max.otl").write_bytes(native(*rows))
    out = run(root, "chMore\nwFULL.OTL\nq", "MAX.OTL")
    assert b"Outline full" in out and b"No room" in out
    assert contents(root / "full.otl") == native(*rows)
    deep = ["H0 First"] + [f"H{i} Level {i}" for i in range(10)]
    (root / "deep.otl").write_bytes(native(*deep))
    out = run(root, "j twSAFE.OTL\nq", "DEEP.OTL")
    assert b"maximum depth" in out
    assert contents(root / "safe.otl") == native("H0 First", "C0 Level 0", *deep[2:])


def check_load_errors(root):
    for data in (native("N0 orphan"), native("H0 x", "N1 y", "H2 z"),
                 native("H0 x", "H2 skip"), native("H0 " + "a" * 71),
                 b"OUTLINE 1\r\nH0 truncated\r\n", native("H0 ok") + b"bad\r\n",
                 native(*["H0 entry"] * 201)):
        (root / "old.otl").write_bytes(native("H0 Original", "N1 Keep"))
        (root / "bad.otl").write_bytes(data)
        out = run(root, "oBAD.OTL\n\n!\nsq", "OLD.OTL")
        assert b"Invalid, incomplete" in out and b"Saved" in out
        assert contents(root / "old.otl") == native("H0 Original!", "N1 Keep")
        assert (root / "bad.otl").read_bytes() == data


def check_files(root):
    path = root / "work.otl"
    path.write_bytes(native("H0 First"))
    other = native("H0 Other")
    (root / "old.txt").write_bytes(b"keep")
    output = run(root, "hSecond\nsoqnwNEW.OTL\neOLD.TXT\nq", "WORK.OTL",
                 after_load=lambda: path.write_bytes(other))
    assert b"File changed on disk" in output and b"Save changes before" in output
    assert b"Discard unsaved" in output and b"File already exists" in output
    assert path.read_bytes() == other and (root / "old.txt").read_bytes() == b"keep"
    assert contents(root / "new.otl") == native("H0 First", "H0 Second")
    assert not list(root.glob("*.tmp"))


def check_save_as(root):
    original = native("H0 First")
    (root / "work.otl").write_bytes(original)
    # A case variant of the active name is still the same CP/M file.
    out = run(root, "hSecond\nwwork.otl\nqnwCOPY.OTL\nhThird\nsq", "WORK.OTL")
    assert (root / "work.otl").read_bytes() == original
    assert b"File already exists" in out and b"Discard unsaved" in out
    assert contents(root / "copy.otl") == native("H0 First", "H0 Second", "H0 Third")


def check_editor(root):
    # emu2 maps terminal Ctrl-H to forward Delete and DEL to Backspace.
    # Delete at end of line is a no-op, then Backspace removes the o.
    out = run(root, "? hRoot\naChild\nnTypo\n\n\x08\x7fe\n-+sTEST.OTL\nq")
    assert b"Keyboard reference" in out
    assert "3 N  Type" in [screen.text[21] for screen in ready_screens(out)]
    assert contents(root / "test.otl") == native("H0 Root", "H1 Child", "N2 Type")
    out = run(root, "wSAME.OTL\nq", "TEST.OTL", steps=[("\nEdited\x1b", READY)])
    assert contents(root / "same.otl") == contents(root / "test.otl")


def check_scrolling(root):
    # Branches 5, 9 and 20 are closed, so stepping up must land on them
    # rather than on a hidden descendant. Compare every complete screen.
    source, visible = [], []
    for i in range(40):
        kind = "C" if i in (5, 9, 20) else "H"
        source.append(f"{kind}0 Item {i}")
        visible.append((len(source), f"{'+' if kind == 'C' else '.'} Item {i}"))
        if kind == "C":
            source += [f"C1 Inner {i}", f"H2 Hidden {i}", f"N1 Note {i}"]
    (root / "long.otl").write_bytes(native(*source))
    moves = "j" * 30 + "k" * 30 + "j" * 25 + "k" * 3 + "j" * 25
    output = run(root, moves + "q", "LONG.OTL")
    frames = ready_screens(output)
    assert len(frames) == len(moves) + 1, len(frames)
    at = first = 0
    for step, frame in enumerate(frames):
        rows = frame.text
        marked = [i for i, colors in enumerate(frame.colors) if colors[0] == "G"]
        if step:
            at = max(0, min(len(visible) - 1, at + (1 if moves[step - 1] == "j" else -1)))
        first = min(max(first, at - 19), at)
        assert rows[1:21] == [text for _, text in visible[first:first + 20]], (step, rows)
        assert marked == [1 + at - first], (step, marked)
        assert f"{visible[at][0]}/{len(source)}  " in rows[0], (step, rows[0])
        assert rows[21] == f"1 H  Item {at}", (step, rows[21])
        assert rows[22].startswith("H Heading   A Child"), (step, rows[22])


if __name__ == "__main__":
    for check in (check_round_trip, check_siblings, check_undo, check_search,
                  check_limits, check_load_errors, check_files, check_save_as, check_editor,
                  check_scrolling):
        with tempfile.TemporaryDirectory() as folder:
            check(Path(folder))
        print("PASS", check.__name__, flush=True)
