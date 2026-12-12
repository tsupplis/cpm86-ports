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
PROMPT = r"^ *(?:0)?B> *(?:\n *)*\n[^\n]*\Z"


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
    # CP/M retains old screen text above its prompt. The active game
    # places the completed status line immediately above the OS status row.
    return guest.until(r"^Level: 1 .*Hp: 12\(12\).*Exp: 1/0[^\n]*\n[^\n]*\Z")


def save(guest):
    guest.monitor("key +shift s -shift")
    guest.until("file name")
    guest.type("\n")


def inventory(guest, dungeon):
    guest.type("i")
    screen = guest.until("press space")
    for item in ("mace", "bow", "arrows", "being worn", "in hand"):
        assert item in screen, (item, screen)
    guest.type(" ")
    # Wait until the inventory region has been restored to the dungeon
    # before posting a modified key to the CP/M console.
    expected = dungeon.splitlines()[1:7]
    for _ in range(90):
        guest.monitor("c 500000")
        if guest.screen().splitlines()[1:7] == expected:
            return
    raise AssertionError("inventory did not return to the dungeon")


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
                        guest.until(r"(?i)you (hit|miss)|defeated the ")
                        return
        guest.type(" " if "-more-" in screen.splitlines()[0] else "30.")
    raise AssertionError(("no adjacent monster", screen))


def video_bytes(guest, address, length):
    guest.monitor(f"save pixels.bin bin {address} {length:x}")
    return (guest.work / "pixels.bin").read_bytes()


def graphics_inventory(guest):
    """Compare the visible dungeon plane before and after the real inventory."""
    guest.type("rogue\n")
    for _ in range(90):
        guest.monitor("c 500000")
        if video_bytes(guest, "40:49", 1) == b"\x0e":
            if any(video_bytes(guest, "a000:3980", 640)):
                break
    else:
        raise AssertionError("graphics status line never appeared")
    # Row zero belongs to messages; rows 1..22 hold the dungeon. Status
    # renders after these rows, so the entire starting map is now available.
    before = video_bytes(guest, "a000:280", 22 * 640)
    assert any(before), "empty dungeon"
    guest.type("i")
    for _ in range(90):
        guest.monitor("c 500000")
        if video_bytes(guest, "a000:280", len(before)) != before:
            break
    else:
        raise AssertionError("inventory did not cover the dungeon")
    guest.type(" ")
    for _ in range(90):
        guest.monitor("c 500000")
        if video_bytes(guest, "a000:280", len(before)) == before:
            return
    raise AssertionError("closing inventory changed dungeon pixels")


def cancel_and_rest(guest, dungeon):
    guest.monitor("key +shift q -shift")
    guest.until("really quit")
    guest.type("n")
    guest.until(r"\A *\n")
    guest.type(".")
    # Inventory is turn-free. Its open and close acknowledge that the game
    # consumed the rest command before another shifted key is delivered.
    inventory(guest, dungeon)


def suite(work, system, image):
    logical = work / "logical.img"
    run(sys.executable, "tools/pack_floppy_320.py", logical, "--format", "cpm86-320",
        "--boot", "ref/bootsect.bin", "--loader", "ref/loader.bin")
    for name in PROGRAM:
        copy_in(logical, ROOT / "games/rogue" / name, name)
    with boot(work, system, image) as guest:
        for i in range(2):
            dungeon = play(guest)
            if i == 1:
                cancel_and_rest(guest, dungeon)
            save(guest)
            guest.until(PROMPT)
    original = copy_out(logical, "rogue.sav", work / "original.sav")
    # The last fields are a 16-bit turn counter and six timestamp shorts.
    record = original.rstrip(b"\x1a")
    turns = int.from_bytes(record[-14:-12], "little")
    assert turns == 1, f"one rest after canceled quit took {turns} turns"
    print("PASS", system, "save and replace; canceled quit and one rest", flush=True)
    with boot(work, system, image) as guest:
        graphics_inventory(guest)
    print("PASS", system, "inventory restores dungeon pixels", flush=True)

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
        dungeon = play(guest, "rogue.sav")
        inventory(guest, dungeon)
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
