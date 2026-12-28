"""Exercise the production EDIX.COM on a private PC DOS 1.1 boot disk."""
from pathlib import Path
import shutil
import subprocess
import tempfile

from pceguest import Guest

ROOT = Path(__file__).resolve().parents[1]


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
    (work / "rom").symlink_to(ROOT / "rom", target_is_directory=True)
    config = (ROOT / "cpm86.cfg").read_text().split("disk {", 1)[0]
    (work / "test.cfg").write_text(config.replace("sdl:lowpass=5000", "null") +
                                  'disk { drive=0 type="auto" file="boot.img" }\n')
    guest = Guest(work)
    try:
        screen = guest.until(r"^F1 Help .*Ctrl-Q Quit$")
        assert screen.splitlines()[0] == "abcd", screen
        guest.monitor("key f1")
        screen = guest.until(r"^F1 or Esc to return$")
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
    with tempfile.TemporaryDirectory(prefix="edix-pce-") as folder:
        verify(Path(folder))
    print("PASS PC DOS EDIX: help, navigation, overwrite, review, undo and saved bytes")
