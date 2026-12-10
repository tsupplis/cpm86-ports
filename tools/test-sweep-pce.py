"""Run SWEEP.CMD in a disposable PCE guest. Inspect copied bytes outside the guest."""

import argparse
import os
from pathlib import Path
import pty
import re
import select
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
PROFILES = {
    "cpm11": ("cpm86.cfg", "cpm86-1.1.img"),
    "ccpm31": ("ccpm86.cfg", "ccpm86-3.1.img"),
    "cdos32": ("cdos32.cfg", "cdos-3.2.img"),
    "cdos41": ("cdos41.cfg", "cdos-4.1.img"),
    "cdos62": ("cdos62.cfg", "cdos-6.2.img"),
}
KEYS = {"?": "+shift slash -shift", " ": "space", ":": "+shift semicolon -shift", ".": "period", "\n": "return"}


class Guest:
    """Advance the monitor in bounded chunks and gate input on guest screen text."""

    def __init__(self, work):
        self.work = work
        self.master, self.slave = pty.openpty()
        self.process = subprocess.Popen(
            ["pce-ibmpc", "-c", "test.cfg", "-t", "null", "-g", "vga"],
            cwd=work,
            stdin=self.slave,
            stdout=self.slave,
            stderr=self.slave,
        )

    def close(self):
        if self.process.poll() is None:
            self.process.kill()
        self.process.wait()
        os.close(self.master)
        os.close(self.slave)

    def monitor(self, command=None):
        # CPU status output also contains lines of dashes. A short PTY
        # read ending on the first dash can look exactly like the prompt.
        # Queue a read-only monitor query after each command and wait for
        # its result. PCE executes both in order, even during startup.
        request = (command + "\n" if command else "") + "m disk.id\n"
        os.write(self.master, request.encode())
        data = bytearray()
        deadline = time.monotonic() + 15
        while not re.search(rb"current disk id is [0-9]+\r?\n-\Z", data):
            wait = deadline - time.monotonic()
            if wait <= 0 or not select.select([self.master], [], [], wait)[0]:
                raise RuntimeError(command, data[-300:])
            data.extend(os.read(self.master, 65536))
        return bytes(data)

    def eject(self, drive):
        # PCE holds the writable floppy in memory. Confirm that the monitor
        # handled this ejection before terminating it and inspecting the image.
        reply = self.monitor(f"m disk.eject {drive}")
        if f"ejecting disk {drive}".encode() not in reply or b"***" in reply:
            raise RuntimeError(f"Failed to eject drive {drive}", reply)

    def screen(self):
        self.monitor("save screen.bin bin b800:0 fa0")
        chars = (self.work / "screen.bin").read_bytes()[::2].decode("cp437")
        return "\n".join(chars[i : i + 80].rstrip() for i in range(0, len(chars), 80))

    def until(self, pattern):
        for _ in range(90):
            self.monitor("c 500000")
            screen = self.screen()
            if re.search(pattern, screen, re.MULTILINE):
                return screen
        raise AssertionError((pattern, screen))

    def type(self, keys):
        for char in keys:
            self.monitor("key " + KEYS.get(char, char))
            self.monitor("c 20000")


def run(*args):
    subprocess.run(args, cwd=ROOT, check=True, timeout=30, stdout=subprocess.DEVNULL)


def select_file(guest, name, ready):
    guest.type("n")
    guest.until(r"Drive/user or mask: *$")
    guest.type(name + "\n")
    guest.until(ready)


def start_from_empty_drive(guest):
    """Check the menu before the first key and follow its N command to B."""
    guest.type("b:sweep c:\n")
    screen = guest.until(r"^C0: \(no match\) >$")
    rows = [line for line in screen.splitlines() if " | " in line]
    assert len(rows) == 6 and all(len(row) < 80 for row in rows), rows
    menu = ["Command:", *rows[:5], "", "Attributes:", rows[5]]
    assert "\n".join(menu) in screen, "Each heading must directly precede its table"
    for row in rows:
        assert [i for i, char in enumerate(row) if char == "|"] == [19, 39, 59], row
    assert "N - Change drive" in rows[0] and "X - Exit to CP/M" in rows[3]
    assert [s.strip() for s in rows[4].split("|")] == [
        "Space/Enter - Next", "B - Back", "? - Help", "Esc - Cancel/exit"
    ]
    assert [s.strip() for s in rows[5].split("|")] == [
        "* = Tagged", "R = Read-only", "S = System", "H = Hidden"
    ]
    guest.type(" ")
    guest.until(r"^C0: \(no match\) >$")
    select_file(guest, "b:", r"^B0: AB CD\.DAT +--- >")
    names = ["AB CD.DAT", "AB.DAT", "NOTE.TXT", "SAMPLE.DAT"]
    for end in range(1, len(names)):
        guest.type(" ")
        screen = guest.until(r"^B0: AB CD\.DAT[^\n]*" + re.escape(names[end]) + (" +R-- >" if names[end] == "SAMPLE.DAT" else " +--- >"))
    row = next(line for line in screen.splitlines() if line.startswith("B0: AB CD.DAT"))
    # Column starts alone miss drifting attributes. Compare the whole VGA
    # row, including the tag position, 8.3 field, flags and input cursor.
    assert row == (
        "B0: AB CD.DAT    ---   AB.DAT       ---  "
        " NOTE.TXT     ---   SAMPLE.DAT   R-- >"
    ), row

    # Start another line with a different first name. A tag in the second
    # column must leave both the selected filename and the next one aligned.
    guest.type("t")
    guest.until(r"1 tagged .*\nB0: SWEEP\.CMD +--- >")
    previous = ["SWEEP.CMD", "SAMPLE.DAT", "NOTE.TXT", "AB.DAT"]
    for name in previous[1:]:
        guest.type("b")
        screen = guest.until(r"^B0: SWEEP\.CMD[^\n]*" + re.escape(name) + r" +(?:---|R--) >$")
    row = next(line for line in screen.splitlines() if line.startswith("B0: SWEEP.CMD"))
    assert row == (
        "B0: SWEEP.CMD    ---  *SAMPLE.DAT   R--  "
        " NOTE.TXT     ---   AB.DAT       --- >"
    ), row
    guest.type(" ")
    guest.until(r"AB\.DAT +---\nB0: NOTE\.TXT +--- >")
    guest.type("?")
    guest.until(r"^B0: NOTE\.TXT +---\n\n +SWEEP  -  File manager\nCommand:")
    select_file(guest, "sample.dat", r"^B0: SAMPLE\.DAT +R-- >")


def identity_check(guest):
    """Open and delete the spaced entry, then read the surviving plain file."""
    select_file(guest, "ab cd.dat", r"^B0: +AB CD\.DAT +--- >")
    guest.type("v")
    guest.until(r"^Spaced file\n\nB0: +AB CD\.DAT")
    guest.type("d")
    guest.until(r"Delete 0/B:AB CD\.DAT\? \[Y/N\]")
    guest.type("y")
    guest.until(r"\[Y/N\] Y\nB0: \(no match\) >$")
    select_file(guest, "ab.dat", r"^B0: +AB\.DAT +--- >")
    guest.type("v")
    guest.until(r"^Plain file\n\nB0: +AB\.DAT")


def rename_and_copy_tags(guest):
    """Rename a system file, hide the tagged selection, then copy it."""
    select_file(guest, "mark.dat", r"Drive/user or mask: mark\.dat\nB0: \(system/hidden only\) >$")
    guest.type("o")
    guest.until(r"^B0: +MARK\.DAT +-S- >")
    guest.type("r")
    guest.until(r"New filename: *$")
    guest.type("moved.dat\n")
    guest.until(r"New filename: moved\.dat\nB0: \(no match\) >$")
    select_file(guest, "moved.dat", r"^B0: +MOVED\.DAT +-S- >")
    guest.type("t")
    guest.until(r"1 tagged .*\nB0:\*MOVED\.DAT +-S- >")
    guest.type("o")
    guest.until(r"B0:\*MOVED\.DAT +-S-\nB0: \(system/hidden only\) >$")
    guest.type("m")
    guest.until(r"Copy to drive/user: *$")
    guest.type("c3:\n")
    guest.until(r"1 of 1 tagged files copied, 0 skipped, 0 failed\nB0: \(system/hidden only\) >$")


def cpm_directory(image, user):
    """Read the fixed directory area of this 320 KiB fixture in logical order."""
    data = image.read_bytes()[4096:6144]
    return {
        bytes(c & 127 for c in e[1:12]): e
        for i in range(0, len(data), 32)
        for e in [data[i : i + 32]]
        if e[0] == user
    }


def verify(profile, config, boot, fat):
    with tempfile.TemporaryDirectory(prefix="sweep-pce-") as directory:
        work = Path(directory)
        shutil.copyfile(boot, work / "boot.img")
        shutil.copytree(ROOT / "rom", work / "rom")
        cfg = re.sub(r"(?m)^disk\s*\{[^{}]*\}", "", config.read_text())
        cfg = cfg.replace("sdl:lowpass=5000", "null")
        cfg = re.sub(r"floppy_disk_drives\s*=\s*2", "floppy_disk_drives = 3", cfg)
        # A is the disposable system disk, B the source, C the destination.
        cfg = (
            re.sub(r"(drive1\s*=\s*0x01)", r"\1\n    drive2 = 0x02", cfg)
            if "drive2" not in cfg
            else cfg
        )
        for drive, name in enumerate(("boot", "src", "dst")):
            cfg += f'\ndisk {{ drive={drive} type="auto" file="{name}.img" }}\n'
        (work / "test.cfg").write_text(cfg)
        logical = work / "logical.img"
        data = bytes(range(256)) * 6 + b"tail"
        (work / "sample.dat").write_bytes(data)
        expected = data
        # A nonzero CP/M user makes accidental writes to user zero observable.
        user = 0 if fat else 3
        target = "c:" if fat else "c3:"
        note = work / "note.txt"
        note.write_bytes(b"First line\r\nSecond line\r\n\x1aAFTER EOF")
        if profile == "cpm11":
            cfg = cfg.replace(
                "stdio:file=/dev/null:flush=1", "stdio:file=printer.txt:flush=1"
            )
            cfg = re.sub(
                r'(serial\s*\{[^}]*?driver\s*=\s*)"[^"]+"',
                r'\g<1>"stdio:file=punch.txt:flush=1"',
                cfg,
            )
            (work / "test.cfg").write_text(cfg)
        for name in ("src", "dst"):
            image = work / (name + ".img")
            if fat:
                # Earlier PC kernels use eight sectors per track, XM uses nine.
                sectors = "9" if profile == "cdos62" else "8"
                run(
                    "mformat",
                    "-C",
                    # Both formats can run within one tick of mtools' serial
                    # generator. These fixtures represent different volumes.
                    "-N",
                    "0x535243" if name == "src" else "0x445354",
                    "-i",
                    image,
                    "-t",
                    "40",
                    "-h",
                    "2",
                    "-n",
                    sectors,
                    "-c",
                    "2",
                    "::",
                )
                if name == "src":
                    for file in (ROOT / "sweep/sweep.cmd", work / "sample.dat", note):
                        run("mcopy", "-i", image, file, "::")
                    run("mattrib", "-i", image, "+h", "+s", "+r", "::note.txt")
                    run("mattrib", "-i", image, "+r", "::sample.dat")
            else:
                run(
                    sys.executable,
                    "tools/pack_floppy_320.py",
                    logical,
                    "--format",
                    "cpm86-320",
                    "--boot",
                    "ref/bootsect.bin",
                    "--loader",
                    "ref/loader.bin",
                )
                if name == "src":
                    run(
                        "cpmcp",
                        "-f",
                        "cpm86-320",
                        logical,
                        ROOT / "sweep/sweep.cmd",
                        work / "sample.dat",
                        note,
                        "0:",
                    )
                    run("cpmchattr", "-f", "cpm86-320", logical, "r", "0:sample.dat")
                    if profile == "cpm11":
                        for filename, message in (
                            ("ab cd.dat", "Spaced file"),
                            ("ab.dat", "Plain file"),
                            ("mark.dat", "Tagged system file"),
                        ):
                            text = work / filename
                            text.write_bytes(message.encode() + b"\r\n\x1a")
                            run(
                                "cpmcp",
                                "-f",
                                "cpm86-320",
                                logical,
                                text,
                                "0:" + filename,
                            )
                        run("cpmchattr", "-f", "cpm86-320", logical, "sa1234", "0:mark.dat")
                        marked = cpm_directory(logical, 0)[b"MARK    DAT"]
                        # Classic CP/M exposes full records, including the bytes after EOF.
                        raw = logical.read_bytes()
                        marked_text = (work / "mark.dat").read_bytes()
                        marked_start = raw.index(marked_text)
                        marked_record = raw[marked_start : marked_start + 128]
                        start = raw.index(data)
                        expected = raw[start : start + ((len(data) + 127) // 128) * 128]
                run(
                    sys.executable,
                    "tools/pack_floppy_order.py",
                    "twist",
                    logical,
                    image,
                )
        guest = Guest(work)
        try:
            guest.monitor()
            prompt = r"^\s*(?:\d+)?A(?::\d*)?>\s*$"
            guest.until(prompt)
            if profile == "cpm11":
                start_from_empty_drive(guest)
            else:
                guest.type("b:sweep b:sample.dat\n")
            guest.until(r"B0: +SAMPLE\.DAT +R-- >")
            guest.type("l")
            guest.until(rf"^{len(expected)} bytes,")
            guest.type("s")
            guest.until(r"^[1-9]\d* KiB free on B:")
            guest.type("c")
            guest.until("Copy to drive/user:")
            guest.type(target + "\n")
            guest.until(rf"Verified {user}/C:SAMPLE\.DAT \({len(expected)} bytes\)")
            guest.until(rf"Verified {user}/C:SAMPLE\.DAT .*\nB0: +SAMPLE\.DAT +R-- >")
            guest.type("c")
            guest.until(r"Copy to drive/user: *$")
            guest.type(target + "\n")
            guest.until(
                rf"Read-only destination: {user}/C:SAMPLE\.DAT\nB0: +SAMPLE\.DAT +R-- >"
            )
            if profile == "cpm11":
                identity_check(guest)
                rename_and_copy_tags(guest)
            guest.type("n")
            guest.until(r"Drive/user or mask: *$")
            guest.type("note.txt\n")
            if fat:
                guest.until(r"Drive/user or mask: note\.txt\nB0: \(system/hidden only\) >$")
                guest.type("o")
                guest.until(r"NOTE\.TXT +RSH >")
                guest.type("d")
                guest.until("Read-only file")
            else:
                # The directory scan may still own the disk after Enter.
                guest.until(r"^B0: +NOTE\.TXT +--- >")
            guest.type("v")
            guest.until(r"^First line\nSecond line\n\nB0: +NOTE\.TXT")
            if profile == "cpm11":
                guest.type("p")
                guest.until(r"Second line\n\nB0: +NOTE\.TXT +---\n\nB0: +NOTE\.TXT +--- >")
                guest.type("y")
                guest.until(
                    r"Second line\n\n(?:B0: +NOTE\.TXT +---\n\n){2}B0: +NOTE\.TXT +--- >"
                )
            if fat:
                # The bundled 4.1 kernel implements the FAT hidden-attribute
                # service. The other two kernels must leave the target absent.
                guest.type("c")
                guest.until(r"Copy to drive/user: *$")
                guest.type(target + "\n")
                if profile == "cdos41":
                    guest.until(r"Verified 0/C:NOTE\.TXT")
                else:
                    guest.until("Destination cannot preserve source attributes")
            guest.type("x")
            guest.until(prompt)
            # Close the destination image at the monitor before host-side inspection.
            guest.eject(2)
            if profile == "cpm11":
                guest.eject(1)
        finally:
            guest.close()
        if fat:
            disk = work / "dst.img"
            run("mcopy", "-i", disk, "::sample.dat", work / "result")
            listing = (
                subprocess.check_output(["mdir", "-b", "-a", "-i", disk, "::"])
                .decode()
                .upper()
                .splitlines()
            )
            assert set(listing) == (
                {"::/SAMPLE.DAT", "::/NOTE.TXT"}
                if profile == "cdos41"
                else {"::/SAMPLE.DAT"}
            ), listing
            for filename in listing:
                flags = (
                    subprocess.check_output(["mattrib", "-i", disk, filename])
                    .decode()
                    .split("::")[0]
                )
                assert "R" in flags, flags
                if filename.endswith("NOTE.TXT"):
                    assert set("HSR").issubset(flags), flags
                    run("mcopy", "-i", disk, filename, work / "note.out")
                    assert (work / "note.out").read_bytes() == note.read_bytes()
        else:
            run(
                sys.executable,
                "tools/pack_floppy_order.py",
                "untwist",
                work / "dst.img",
                logical,
            )
            run(
                "cpmcp",
                "-f",
                "cpm86-320",
                logical,
                f"{user}:sample.dat",
                work / "result",
            )
            files = cpm_directory(logical, user)
            expected_names = {b"SAMPLE  DAT"}
            if profile == "cpm11":
                expected_names.add(b"MOVED   DAT")
            assert set(files) == expected_names and files[b"SAMPLE  DAT"][9] & 128, files
            if profile == "cpm11":
                # Compare the directory bits and the actual content of both
                # surviving files independently of Sweep's cached snapshot.
                run("cpmcp", "-f", "cpm86-320", logical, f"{user}:moved.dat", work / "tag.out")
                assert (work / "tag.out").read_bytes() == marked_record
                flags = bytes(c & 128 for c in marked[1:12])
                assert bytes(c & 128 for c in files[b"MOVED   DAT"][1:12]) == flags
                run(
                    sys.executable,
                    "tools/pack_floppy_order.py",
                    "untwist",
                    work / "src.img",
                    logical,
                )
                files = cpm_directory(logical, 0)
                assert b"MARK    DAT" not in files
                assert bytes(c & 128 for c in files[b"MOVED   DAT"][1:12]) == flags
                run("cpmcp", "-f", "cpm86-320", logical, "0:moved.dat", work / "renamed.out")
                renamed = (work / "renamed.out").read_bytes()
                assert renamed == marked_text
                assert b"AB      DAT" in files and b"AB CD   DAT" not in files, files
        result = (work / "result").read_bytes()
        assert result == expected, (len(result), len(expected))
        if profile == "cpm11":
            for device in ("printer.txt", "punch.txt"):
                actual = (work / device).read_bytes()
                assert actual == note.read_bytes().split(b"\x1a")[0], (device, actual)
        print(
            f"PASS {boot.name} {'FAT' if fat else 'CP/M'} browse, length, binary copy and exit",
            flush=True,
        )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile", choices=[*PROFILES, "all"])
    parser.add_argument(
        "--boot", type=Path, help="override with another compatible boot image"
    )
    parser.add_argument(
        "--fat", action="store_true", help="use FAT data disks for DOS-capable kernels"
    )
    args = parser.parse_args()
    if args.profile == "all" and (args.fat or args.boot):
        parser.error("--fat and --boot apply to a single profile")
    profiles = PROFILES if args.profile == "all" else [args.profile]
    for profile in profiles:
        config, boot = PROFILES[profile]
        media = [args.fat or profile == "cdos62"]
        if args.profile == "all" and profile in ("cdos32", "cdos41"):
            media.append(True)
        for fat in media:
            verify(profile, ROOT / config, args.boot or ROOT / "ref" / boot, fat)
