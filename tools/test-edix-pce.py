"""Exercise the production EDIX binaries on private PC DOS and Concurrent CP/M disks."""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from pceguest import Guest

ROOT = Path(__file__).resolve().parents[1]


def configure(work, machine, second=""):
    (work / "rom").symlink_to(ROOT / "rom", target_is_directory=True)
    config = (ROOT / machine).read_text().split("disk {", 1)[0]
    (work / "test.cfg").write_text(config.replace("sdl:lowpass=5000", "null") +
                                  'disk { drive=0 type="auto" file="boot.img" }\n' + second)


def protected_disk(work):
    """A write error must return to the editor. DOS 1 itself offers only
    Abort, Retry and Ignore, and Abort would discard the document."""
    source = ROOT / "ref/pcdos-1.1.img"
    for name in ("boot.img", "b.img"):
        shutil.copyfile(source, work / name)
    (work / "T.TXT").write_bytes(b"one\r\ntwo\r\n")
    (work / "AUTOEXEC.BAT").write_bytes(b"EDIX B:T.TXT\r\n")
    for disk, files in (("boot.img", [ROOT / "prod/edix/edix.com", "AUTOEXEC.BAT"]), ("b.img", ["T.TXT"])):
        subprocess.run(["mcopy", "-o", "-i", disk, *files, "::"], cwd=work, check=True, timeout=10)
    before = (work / "b.img").read_bytes()
    configure(work, "cpm86.cfg", 'disk { drive=1 type="auto" file="b.img" readonly=1 }\n')
    guest = Guest(work)
    try:
        guest.until(r"^F1 Help .*Ctrl-Q Quit$")
        guest.type("x")
        for column in (2, 3):
            guest.until(rf"T\.TXT \*  Ln 1/3 Col {column}$")
            guest.monitor("key +ctrl s -ctrl")
            screen = guest.until(r"^Cannot save there\. Save as:")
            assert screen.splitlines()[:3] == ["xone", "two", ""], screen
            guest.monitor("key esc")
            guest.monitor("key right")
        guest.monitor("key +ctrl a -ctrl")
        guest.until(r"^Save as:")
        guest.type("a:r.txt\n")
        guest.until(r"^Saved\.")
        guest.monitor("key +ctrl q -ctrl")
        guest.until(r"^A>$")
        guest.eject(0)
    finally:
        guest.close()

    def read(disk, name):
        return subprocess.check_output(["mtype", "-i", disk, "::" + name], timeout=10)
    assert read(work / "boot.img", "R.TXT") == b"xone\r\ntwo\r\n"
    assert read(work / "boot.img", "COMMAND.COM") == read(source, "COMMAND.COM")
    assert (work / "b.img").read_bytes() == before


LINES = [f"line {i} " + chr(65 + i % 26) * (i % 50) for i in range(60)]


def check_scrolling(guest, height):
    """Cross both edges, then add and remove lines. Compare every row."""
    def expect(top, row, text):
        guest.until(rf"Ln {row + 1}/{len(text)} Col 1$")
        guest.monitor("c 300000")
        screen = guest.screen().splitlines()
        assert screen[:height] == [line.rstrip() for line in text[top:top+height]], (row, screen)
        assert re.search(rf"Ln {row + 1}/{len(text)} Col 1$", screen[height]), (row, screen)
        assert not re.search(r"line \d|EDIX B", screen[height+1]), (row, screen)
        # CP/M may keep its own status line in row 25.
        assert not any(re.search(r"line \d|EDIX B|F1 Help", rest)
                       for rest in screen[height+2:]), (row, screen)

    guest.until(r"Ctrl-Q Quit")
    for row in range(1, height + 3):
        guest.monitor("key down")
        expect(max(0, row - height + 1), row, LINES)
        if row == 1:
            assert guest.screen().splitlines()[height+1].startswith("F1 Help ")
    for row in range(height + 1, -1, -1):
        guest.monitor("key up")
        expect(min(3, row), row, LINES)
    # A new or removed line moves only the rows below the caret.
    caret = 0
    for row in (0, 10, height - 1):
        while caret < row:
            guest.monitor("key down")
            caret += 1
            expect(0, caret, LINES)
        longer = LINES[:row] + [""] + LINES[row:]
        top = int(row == height - 1)  # Enter in the last row also scrolls
        for key, moved, text in (("return", 1, longer), ("backspace", 0, LINES),
                                 ("+ctrl z -ctrl", 1, longer), ("+ctrl z -ctrl", 0, LINES)):
            guest.monitor("key " + key)
            expect(top, row + moved, text)


def scrolling(work):
    disk = work / "boot.img"
    shutil.copyfile(ROOT / "ref/pcdos-1.1.img", disk)
    (work / "T.TXT").write_bytes("\r\n".join(LINES).encode())
    (work / "AUTOEXEC.BAT").write_bytes(b"EDIX T.TXT\r\n")
    subprocess.run(["mcopy", "-o", "-i", disk, ROOT / "prod/edix/edix.com", "T.TXT", "AUTOEXEC.BAT", "::"],
                   cwd=work, check=True, timeout=10)
    configure(work, "cpm86.cfg")
    guest = Guest(work)
    try:
        check_scrolling(guest, 23)
    finally:
        guest.close()


def cpm_scrolling(work, boot="cpm86-1.1.img", machine="cpm86.cfg"):
    # Single-user CP/M has no byte count, so fill the last record with Ctrl-Z.
    text = "\r\n".join(LINES).encode()
    text += b"\x1a" * (-len(text) % 128)
    guest = cpm_guest(work, text, boot=boot, machine=machine)
    try:
        guest.until(r"^\s*0?A>\s*$")
        guest.type("b:edix b:t.txt\n")
        check_scrolling(guest, 22)
    finally:
        guest.close()


def concurrent_scrolling(work):
    cpm_scrolling(work, "ccpm86-3.1.img", "ccpm86.cfg")


def cpm_guest(work, text, options="", boot="ccpm86-3.1.img", machine="ccpm86.cfg"):
    """Boot CP/M-86, by default Concurrent 3.1, with EDIX and T.TXT on drive B."""
    shutil.copyfile(ROOT / "ref" / boot, work / "boot.img")
    (work / "t.txt").write_bytes(text)
    logical = work / "logical.img"
    for args in ([sys.executable, "tools/pack_floppy_320.py", logical, "--format", "cpm86-320",
                  "--boot", "ref/bootsect.bin", "--loader", "ref/loader.bin"],
                 ["cpmcp", "-f", "cpm86-320", logical, "prod/edix/edix.cmd", work / "t.txt", "0:"],
                 [sys.executable, "tools/pack_floppy_order.py", "twist", logical, work / "b.img"]):
        subprocess.run(args, cwd=ROOT, check=True, timeout=10)
    configure(work, machine, f'disk {{ drive=1 type="auto" file="b.img" {options} }}\n')
    return Guest(work)


def concurrent_protected(work):
    """A disk error must reach EDIX, not the system's Retry, Ignore, Accept."""
    guest = cpm_guest(work, b"one\r\ntwo\r\n", "readonly=1")
    before = (work / "b.img").read_bytes()
    try:
        guest.until(r"^\s*0?A>\s*$")
        guest.type("b:edix b:t.txt\n")
        guest.until(r"Ctrl-Q Quit")
        guest.type("x")
        guest.until(r"T\.TXT \*")
        guest.monitor("key +ctrl s -ctrl")
        screen = guest.until(r"^Cannot save there\. Save as:|Retry, Ignore")
        assert "Cannot save there." in screen, screen
        assert screen.splitlines()[:3] == ["xone", "two", ""], screen
        guest.monitor("key esc")
        guest.until(r"^Cancelled\.")
        guest.monitor("key +ctrl a -ctrl")
        guest.until(r"^Save as:")
        guest.type("a:r.txt\n")
        guest.until(r"^Saved\.")
        guest.monitor("key +ctrl q -ctrl")
        guest.until(r"^\s*0?A>\s*$")
        guest.eject(0)
    finally:
        guest.close()
    logical, saved = work / "logical.img", work / "r.txt"
    for args in ([sys.executable, "tools/pack_floppy_order.py", "untwist", work / "boot.img", logical],
                 ["cpmcp", "-f", "cpm86-320", logical, "0:r.txt", saved]):
        subprocess.run(args, cwd=ROOT, check=True, timeout=10)
    assert saved.read_bytes().rstrip(b"\x1a") == b"xone\r\ntwo\r\n"
    assert (work / "b.img").read_bytes() == before


def concurrent_copy(work):
    """Ctrl-C is Copy even while cooked output is painting a frame."""
    guest = cpm_guest(work, (b"line of text here " * 4 + b"\r\n") * 200)
    try:
        guest.until(r"^\s*0?A>\s*$")
        guest.type("b:edix b:t.txt\n")
        guest.until(r"Ctrl-Q Quit")
        # Sweep the keystroke across the repaint started by each page move.
        for step in range(1, 27):
            guest.monitor("key " + ("pageup" if step % 2 else "pagedown"))
            guest.monitor(f"c {8000 * step}")
            guest.monitor("key +ctrl c -ctrl")
            guest.monitor("c 600000")
        guest.until(r"^Select text with Ctrl-B")
        guest.type("x")
        guest.until(r"T\.TXT \*")
    finally:
        guest.close()


def verify(work):
    disk = work / "boot.img"
    shutil.copyfile(ROOT / "ref/pcdos-1.1.img", disk)
    (work / "EDIT.TXT").write_bytes(b"abcd")
    # PC DOS 1.1 folds C1h to 'A' when parsing an FCB. A second launch
    # must reject the spelling before it can load the existing A.TXT.
    (work / "A.TXT").write_bytes(b"ALIAS SENTINEL")
    (work / "AUTOEXEC.BAT").write_bytes(b"EDIX EDIT.TXT\r\nEDIX \xc1.TXT\r\n")
    subprocess.run(
        ["mcopy", "-o", "-i", disk, ROOT / "prod/edix/edix.com",
         work / "EDIT.TXT", work / "A.TXT", work / "AUTOEXEC.BAT", "::"],
        check=True, timeout=10,
    )

    # Use the repository's PC hardware configuration with one private floppy.
    configure(work, "cpm86.cfg")
    guest = Guest(work)
    try:
        screen = guest.until(r"^F1 Help .*Ctrl-Q Quit$")
        assert screen.splitlines()[0] == "abcd", screen
        # BIOS output drags the cursor along. It must stay hidden until the
        # frame is complete, then come back with its original shape.
        before = guest.cursor()
        guest.monitor("key f1")
        states = [guest.cursor() for _ in range(150)]
        screen = guest.until(r"^F1 or Esc to return$")
        after = guest.cursor()
        moving = [state for state in states if state[:2] not in (before[:2], after[:2])]
        assert len(moving) > 5, "no sample taken during the repaint"
        assert all(shape & 0x2000 for _, _, shape in moving), ("visible cursor motion", moving)
        assert after[2] == before[2] and not after[2] & 0x2000, (before, after)
        rows = screen.splitlines()
        assert rows[0] == "EDIX Help" and rows[24] == "F1 or Esc to return", screen
        for binding in ("Ctrl-G", "Ctrl-Left/Right", "Ins / Ctrl-K", "Ctrl-W"):
            assert binding in screen, (binding, screen)
        # Each line now has two cells. Check the complete labels in their
        # own column, including the last character of the longest label.
        left = [row[:40].strip() for row in rows[1:24]]
        right = [row[40:].strip() for row in rows[1:24]]
        for label in ("MOVEMENT", "EDITING", "SELECTION", "Ctrl-J          Page down",
                      "Ctrl-B then move  Select text", "Backspace / Del Delete left / at cursor",
                      "Ctrl-Z          Undo (five edits)", "Ctrl-Left/Right Prev/next word (BIOS)"):
            assert label in left, (label, left)
        for label in ("FIND", "REPLACE", "FILES AND HELP", "Ctrl-F          Find and select a match",
                      "Y / N / A     Replace / skip / all", "F1 / Ctrl-L     Help"):
            assert label in right, (label, right)
        guest.monitor("key f1")
        guest.until(r"^F1 Help .*Ctrl-Q Quit$")
        guest.monitor("key +ctrl g -ctrl")
        guest.until(r"^Go to line:")
        guest.type("1\n")
        guest.until(r"^EDIX .*Ln 1/1 Col 1$")
        guest.monitor("key +ctrl right -ctrl")
        guest.until(r"Ln 1/1 Col 5$")
        guest.monitor("key +ctrl left -ctrl")
        guest.until(r"Ln 1/1 Col 1$")
        guest.monitor("key right")
        guest.until(r"Ln 1/1 Col 2$")
        # Ctrl-Backspace sends 7Fh. Only the following Delete should edit.
        guest.monitor("key +ctrl backspace -ctrl")
        screen = guest.until(r"Ln 1/1 Col 2$")
        assert screen.splitlines()[0] == "abcd", screen
        guest.monitor("key delete")
        guest.until(r"^acd$")
        guest.monitor("key +ctrl z -ctrl")
        guest.until(r"^abcd$")
        guest.monitor("key end")
        guest.until(r"Ln 1/1 Col 5$")
        guest.monitor("key backspace")
        guest.until(r"^abc$")
        guest.monitor("key +ctrl z -ctrl")
        guest.until(r"^abcd$")
        guest.monitor("key home")
        guest.until(r"Ln 1/1 Col 1$")
        guest.monitor("key insert")
        guest.until(r"^EDIX OVR ")
        guest.type("z")
        guest.until(r"^zbcd$")
        guest.monitor("key +ctrl z -ctrl")
        guest.until(r"^abcd$")
        guest.monitor("key insert")
        guest.until(r"^Insert mode\.$")
        guest.monitor("key +ctrl w -ctrl")
        guest.until(r"^Review \(ignore case\):")
        guest.type("bc\n")
        guest.until(r"^With:")
        guest.type("z\n")
        guest.until(r"^Y replace  N skip  A all  Esc cancel$")
        guest.type("y")
        guest.until(r"^azd$")
        guest.monitor("key +ctrl z -ctrl")
        guest.until(r"^abcd$")
        guest.type("x")
        guest.until(r"^xabcd$")
        guest.monitor("key +ctrl s -ctrl")
        guest.until(r"^Saved\.$")
        guest.monitor("key +ctrl q -ctrl")
        screen = guest.until(r"^(?:EDIX: Invalid parameter\.|ALIAS SENTINEL)$")
        assert "EDIX: Invalid parameter." in screen.splitlines(), screen
        guest.until(r"^A>$")
        guest.eject(0)
    finally:
        guest.close()

    result = work / "result.txt"
    subprocess.run(["mcopy", "-i", disk, "::EDIT.TXT", result], check=True, timeout=10)
    saved = result.read_bytes()
    assert saved == b"xabcd", saved


if __name__ == "__main__":
    for check, label in (
        (verify, "PC DOS EDIX: help, navigation, overwrite, review, undo and saved bytes"),
        (protected_disk, "PC DOS EDIX: write-protected disk, then Save As to another drive"),
        (scrolling, "PC DOS EDIX: one-row scrolling, new and removed lines"),
        (cpm_scrolling, "CP/M-86 EDIX: one-row scrolling, new and removed lines"),
        (concurrent_scrolling, "Concurrent CP/M EDIX: one-row scrolling, new and removed lines"),
        (concurrent_protected, "Concurrent CP/M EDIX: write-protected disk, then Save As to another drive"),
        (concurrent_copy, "Concurrent CP/M EDIX: Ctrl-C during screen output"),
    ):
        with tempfile.TemporaryDirectory(prefix="edix-pce-") as folder:
            check(Path(folder))
        print("PASS " + label, flush=True)
