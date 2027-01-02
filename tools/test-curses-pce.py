"""Run the shipped PDCurses demos against the ports reference consoles."""
import argparse
import re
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


class DisplayGuest(Guest):
    def screen(self):
        # The VGA start register counts character cells. DOS Plus advances
        # it when the shell scrolls, including after a fullscreen CMD exits.
        state = self.monitor("s video")
        start = int(re.search(rb"VGA: ADDR=([0-9A-Fa-f]+)", state)[1], 16)
        if start == 0:
            return super().screen()
        self.monitor("save screen.bin bin b800:0 8000")
        cells = (self.work / "screen.bin").read_bytes()[::2]
        start %= len(cells)
        visible = (cells + cells)[start:start + 2000].decode("cp437")
        return "\n".join(visible[i:i + 80].rstrip() for i in range(0, 2000, 80))


def make_disk(work, fat):
    """CDOS XM reads these commands from a 360K FAT data disk."""
    programs = [ROOT / "libraries/curses" / (name + ".cmd") for name in ("smoke", "firework", "ptest", "apitest", "keytest")]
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


def check_keys(guest):
    """KEYTEST must see each typed character once and no function key, and
    remove a stray line in a full repaint."""
    guest.type("b:keytest\n")
    guest.until(r"PAINTING \d")
    for key in "abc":
        guest.type(key)
        guest.monitor("c 400000")
    rows = guest.until(r"PAINTED: 97 98 99 END").splitlines()
    assert rows[0] == "PAINTING 19" and rows[2:22] == ["²" * 79] * 20 and not any(rows[22:24]), rows
    guest.type("x")
    guest.until("TYPE AHEAD")
    guest.monitor("key f1")
    guest.monitor("c 20000")
    guest.type("yz")
    guest.until("FLUSHED: END")
    guest.type("x")
    guest.until("KEYS:")
    guest.type("a")
    for key in ("f1", "insert", "delete", "f10"):
        guest.monitor("key " + key)
        guest.monitor("c 300000")
    guest.type("b")
    guest.until("KEYS: 97 98$")
    guest.type("q")
    guest.until("KEYTEST DONE")
    guest.until(PROMPT)


def check_demos(guest, name):
    guest.until(PROMPT)
    guest.type("b:apitest\n")
    # File I/O and the clock check each get a bounded wait. On CDOS XM
    # their combined runtime can exceed a single guest wait.
    screen = guest.until(r"PDCurses (timing check|API failure)")
    if "PDCurses API failure" in screen:
        raise AssertionError(screen)
    screen = guest.until(r"PDCurses API (passed|failure)")
    if "PDCurses API failure" in screen:
        raise AssertionError(screen)
    guest.until(PROMPT)
    print(f"PASS {name} window, pad, formatting, startup and timing regressions", flush=True)

    check_keys(guest)
    print(f"PASS {name} keys while painting, flushed and function keys", flush=True)

    guest.type("b:smoke\n")
    screen = guest.until(r"^└─{78}┘$")
    rows = screen.splitlines()
    assert rows[0] == "┌" + "─" * 78 + "┐", screen
    assert rows[23] == "└" + "─" * 78 + "┘", screen
    assert all(row.startswith("│") and row.endswith("│") for row in rows[1:23]), screen
    assert [row[38:41] for row in rows[12:15]] == ["┌┬┐", "├┼┤", "└┴┘"], screen
    for key in KEYS:
        guest.monitor("key " + key)
        guest.until(r"^│    " + key.upper() + r" +│$")
    guest.type("q")
    guest.until("PDCurses smoke passed")
    guest.until(PROMPT)
    print(f"PASS {name} CP437 border and junctions, 8 navigation keys", flush=True)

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
        guest = DisplayGuest(work)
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
