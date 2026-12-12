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
        guest.monitor("key f1")
        guest.until(r"^F1 Help .*Ctrl-Q Quit$")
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
    print("PASS PC DOS EDIX: F1 help, edit, save, quit and exact file contents")
