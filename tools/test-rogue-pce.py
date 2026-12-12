"""Check Rogue's production overlays with record-oriented CP/M floppy I/O."""
from contextlib import contextmanager
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from pceguest import Guest, KEYS

KEYS["-"] = "minus"

ROOT = Path(__file__).resolve().parents[1]
PROGRAM = ("rogue.cmd", "init.ovr", "load.ovr", "save.ovr", "score.ovr")
PROMPT = r"^\s*0?B>\s*$"


def run(*args):
    subprocess.run(args, cwd=ROOT, timeout=30, check=True)


def copy_in(image, source, name):
    run("cpmcp", "-f", "cpm86-320", image, source, "0:" + name)


def copy_out(image, name, target):
    run("cpmcp", "-f", "cpm86-320", image, "0:" + name, target)
    return target.read_bytes()


@contextmanager
def boot(work, system, guest_image):
    """Eject before inspecting the staged disk so guest writes are flushed."""
    logical = work / "logical.img"
    disk = work / "games.img"
    order = ROOT / "tools/pack_floppy_order.py"
    run(sys.executable, order, "twist", logical, disk)
    shutil.copyfile(ROOT / "ref" / guest_image, work / "boot.img")
    config = (ROOT / (system + ".cfg")).read_text().split("disk {")[0]
    (work / "test.cfg").write_text(config.replace("sdl:lowpass=5000", "null") +
        'disk { drive=0 type="auto" file="boot.img" }\n'
        'disk { drive=1 type="auto" file="games.img" }\n')
    guest = Guest(work)
    try:
        guest.until(r"^\s*0?A>\s*$")
        guest.type("b:\n")
        guest.until(PROMPT)
        yield guest
        guest.eject(1)
    finally:
        guest.close()
    run(sys.executable, order, "untwist", disk, logical)


def play(guest, filename=""):
    guest.type("rogue -t " + filename + "\n")
    return guest.until(r"^Level: 1 .*Hp: 12\(12\)")


def save(guest):
    guest.monitor("key +shift s -shift")
    guest.until("file name")
    guest.type("\n")


def inventory(guest):
    guest.type("i")
    screen = guest.until("press space")
    for item in ("mace", "bow", "arrows", "being worn", "in hand"):
        assert item in screen, (item, screen)
    guest.type(" ")


def fight(guest):
    """Wait for a wandering monster, then attack it with the equipped mace."""
    moves = {(-1, -1): "y", (0, -1): "k", (1, -1): "u",
             (-1, 0): "h", (1, 0): "l",
             (-1, 1): "b", (0, 1): "j", (1, 1): "n"}
    for _ in range(60):
        guest.monitor("c 500000")
        screen = guest.screen()
        rows = [s.ljust(80) for s in screen.splitlines()[1:23]]
        for y, row in enumerate(rows):
            x = row.find("@")
            if x < 0:
                continue
            for (dx, dy), key in moves.items():
                if 0 <= x+dx < 80 and 0 <= y+dy < len(rows):
                    if "A" <= rows[y+dy][x+dx] <= "Z":
                        if "-more-" in screen.splitlines()[0]:
                            guest.type(" ")
                        guest.type(key)
                        guest.until(r"(?i)you (hit|miss|defeated)")
                        return
        guest.type(" " if "-more-" in screen.splitlines()[0] else "30.")
    raise AssertionError(("no adjacent monster", screen))


def suite(work, system, image):
    logical = work / "logical.img"
    run(sys.executable, "tools/pack_floppy_320.py", logical, "--format", "cpm86-320",
        "--boot", "ref/bootsect.bin", "--loader", "ref/loader.bin")
    for name in PROGRAM:
        copy_in(logical, ROOT / "rogue" / name, name)
    with boot(work, system, image) as guest:
        for i in range(2):
            play(guest)
            save(guest)
            guest.until(PROMPT)
    original = copy_out(logical, "rogue.sav", work / "original.sav")
    print("PASS", system, "save and replace", flush=True)

    # Occupied backup must stop replacement before touching the old save.
    (work / "guard").write_bytes(b"existing backup".ljust(128, b"!"))
    copy_in(logical, work / "guard", "rogue.bak")
    with boot(work, system, image) as guest:
        play(guest)
        save(guest)
        guest.until("-more-")
        guest.type(" ")
        guest.until("cannot back up existing save")
    assert copy_out(logical, "rogue.sav", work/"kept") == original
    assert copy_out(logical, "rogue.bak", work/"bak") == (work/"guard").read_bytes()
    print("PASS", system, "failed replacement preserves both files", flush=True)

    # The first string follows three 16-bit scalars; its destination is 8 bytes.
    damaged = bytearray(original)
    damaged[6:8] = (9).to_bytes(2, "little")
    (work / "bad").write_bytes(damaged)
    copy_in(logical, work / "bad", "bad.sav")
    (work / "extra").write_bytes(original + bytes([0x1a])*128)
    copy_in(logical, work / "extra", "extra.sav")
    with boot(work, system, image) as guest:
        for name, message in (("bad.sav", "invalid saved string length"),
                              ("extra.sav", "bad save file ending")):
            guest.type("rogue -t " + name + "\n")
            guest.until(message)
            guest.until(PROMPT)
            print("PASS", system, name, flush=True)
        play(guest, "rogue.sav")
        inventory(guest)
        guest.monitor("key +shift q -shift")
        guest.until("really quit")
        guest.type("n")
        fight(guest)
        print("PASS", system, "restored equipment and combat after canceled quit", flush=True)


with tempfile.TemporaryDirectory(prefix="rogue-regression-") as directory:
    work = Path(directory)
    shutil.copytree(ROOT / "rom", work / "rom")
    for system, image in (("ccpm86", "ccpm86-3.1.img"), ("cpm86", "cpm86-1.1.img")):
        suite(work, system, image)
