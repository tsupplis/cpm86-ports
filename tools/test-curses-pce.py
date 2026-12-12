"""Run the shipped PDCurses demos against the ports reference consoles."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from pceguest import Guest

ROOT = Path(__file__).resolve().parent.parent
PROMPT = r"^\s*(?:0?A|A:\\?)>\s*$"
KEYS = ("up", "down", "left", "right", "home", "end", "pageup", "pagedown")
SYSTEMS = (
    ("cpm86", "cpm86-1.1"),
    ("ccpm86", "ccpm86-3.1"),
    ("cdos32", "cdos-3.2"),
    ("cdos41", "cdos-4.1"),
    ("cdos62", "cdos-6.2"),
)


def make_disk(work, fat):
    """CDOS XM reads these commands from a 360K FAT data disk."""
    programs = [ROOT / "curses" / (name + ".cmd") for name in ("smoke", "firework", "ptest")]
    disk = work / "demos.img"

    def run(*args):
        subprocess.run(args, cwd=ROOT, check=True)

    if fat:
        run("mformat", "-C", "-i", disk, "-f", "360", "::")
        run("mcopy", "-i", disk, *programs, "::")
    else:
        raw = work / "logical.img"
        run(sys.executable, "tools/pack_floppy_320.py", raw, "--format", "cpm86-320",
            "--boot", "ref/bootsect.bin", "--loader", "ref/loader.bin")
        run("cpmcp", "-f", "cpm86-320", raw, *programs, "0:")
        run(sys.executable, "tools/pack_floppy_order.py", "twist", raw, disk)


def check_demos(guest, name):
    guest.until(PROMPT)
    guest.type("b:smoke\n")
    guest.until(r"^\+-{78}\+$[\s\S]*Press Q to exit")
    for key in KEYS:
        guest.monitor("key " + key)
        guest.until(r"^\|    " + key.upper() + r" +\|$")
    guest.type("q")
    guest.until("PDCurses smoke passed")
    guest.until(PROMPT)
    print(f"PASS {name} keyboard and border (8 navigation keys)", flush=True)

    guest.type("b:firework\n")
    guest.until(r"-\+\-|\+\#\+|## ##")
    guest.type("q")
    guest.until(PROMPT)
    print(f"PASS {name} fireworks and return to shell", flush=True)

    guest.type("b:ptest\n")
    guest.until("-pan3-")
    guest.type(" ")
    guest.until("h3 s1 s2 s4 s5;")
    screen = guest.until("-pan5-")
    if "-pan3-" in screen:
        raise AssertionError("Hidden panel 3 is still visible")
    guest.type("q")
    guest.until(PROMPT)
    print(f"PASS {name} overlapping panels, hide/show and exit", flush=True)


def check_system(profile, boot):
    with tempfile.TemporaryDirectory(prefix="curses-pce-") as directory:
        work = Path(directory)
        shutil.copytree(ROOT / "rom", work / "rom")
        shutil.copyfile(boot, work / "boot.img")
        make_disk(work, profile == "cdos62")
        base = (ROOT / (profile + ".cfg")).read_text().split("disk {", 1)[0]
        (work / "test.cfg").write_text(base.replace("sdl:lowpass=5000", "null") +
            'disk { drive=0 type="auto" file="boot.img" }\n'
            'disk { drive=1 type="auto" file="demos.img" }\n')
        guest = Guest(work)
        try:
            check_demos(guest, boot.stem)
        finally:
            guest.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dosplus", type=Path, help="additional DOS Plus 1.2 boot image")
    args = parser.parse_args()
    for profile, name in SYSTEMS:
        check_system(profile, ROOT / "ref" / (name + ".img"))
    if args.dosplus:
        check_system("cpm86", args.dosplus)
