"""Check the shipped games' default displays on actual PCE video adapters."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from pceguest import Guest

ROOT = Path(__file__).resolve().parents[1]
GAMES = ("sokoban", "foundry", "blackjak")
PROMPT = r"^\s*(?:0)?A>\s*$"


def run(*args):
    subprocess.run(args, cwd=ROOT, check=True, timeout=30)


def memory(guest, address, size):
    guest.monitor(f"save sample.bin bin {address} {size:x}")
    return (guest.work / "sample.bin").read_bytes()


def region(guest, mode, x, y, width, height):
    """Read byte-aligned cells. CGA interleaves rows, EGA reads one plane."""
    segment, stride, pixels = {
        4: ("b800", 80, 4), 13: ("a000", 40, 8), 19: ("a000", 320, 1)
    }[mode]
    end = 16384 if mode == 4 else stride * (y + height)
    frame = memory(guest, segment + ":0", end)
    rows = []
    for row in range(y, y + height):
        start = ((row % 2)*8192 + (row//2)*stride if mode == 4 else row*stride)
        start += x//pixels
        rows.append(frame[start:start + width//pixels])
    return b"".join(rows)


def until(guest, description, predicate):
    for _ in range(90):
        guest.monitor("c 500000")
        if predicate():
            return
    raise AssertionError(description)


def play(guest, game, mode):
    guest.until(PROMPT)
    guest.type("b:" + game + "\n")
    if mode == 7:
        guest.until({"sokoban": "(?i)packets:", "foundry": "INCOMING",
                     "blackjak": "7777 shuffle"}[game])
        guest.type("0\n" if game == "blackjak" else "q")
    else:
        until(guest, f"{game}: expected BIOS mode {mode:02x}",
              lambda: memory(guest, "40:49", 1) == bytes([mode]))
        if game == "sokoban":
            # BIOS teletype scrolls when the last screen cell is written.
            # Both the left label and the right help marker must stay on row 24.
            until(guest, "Sokoban status line",
                  lambda: any(region(guest, mode, 0, 192, 16, 8))
                  and any(region(guest, mode, 304, 192, 16, 8)))
            until(guest, "initial push counter",
                  lambda: any(region(guest, mode, 240, 192, 8, 8)))
            original = region(guest, mode, 80, 32, 160, 128)
            guest.type("k")
            until(guest, "Sokoban move", lambda: region(guest, mode, 80, 32, 160, 128) != original)
            guest.type("u")
            until(guest, "Sokoban undo", lambda: region(guest, mode, 80, 32, 160, 128) == original)
            guest.type("q")
        elif game == "foundry":
            until(guest, "Foundry score label", lambda: any(region(guest, mode, 136, 96, 40, 8)))
            guest.type("q")
        else:
            until(guest, "Blackjack wager prompt", lambda: any(region(guest, mode, 0, 176, 320, 8)))
            guest.type("5\n")
            # A card has a dark edge and a light face against the single-color felt.
            until(guest, "Blackjack player cards",
                  lambda: len(set(region(guest, mode, 144, 84, 32, 32))) > 1)
            guest.monitor("key esc")
    guest.until(PROMPT)


def main():
    with tempfile.TemporaryDirectory(prefix="ports-games-") as tmp:
        work = Path(tmp)
        shutil.copytree(ROOT / "rom", work / "rom")
        logical = work / "logical.img"
        run(sys.executable, "tools/pack_floppy_320.py", logical, "--format", "cpm86-320",
            "--boot", "ref/bootsect.bin", "--loader", "ref/loader.bin")
        run("cpmcp", "-f", "cpm86-320", logical, *(ROOT/"games"/g/(g+".cmd") for g in GAMES), "0:")
        run(sys.executable, "tools/pack_floppy_order.py", "twist", logical, work/"games.img")
        displays = (("vga", 19), ("cga", 4), ("mda", 7), ("ega", 13))
        for system, boot, adapters in (
            ("cpm86", "cpm86-1.1.img", displays),
            ("ccpm86", "ccpm86-3.1.img", (("vga", 19), ("ega", 13))),
        ):
            config = (ROOT / (system + ".cfg")).read_text().split("disk {")[0]
            (work / "test.cfg").write_text(config.replace("sdl:lowpass=5000", "null") +
                'disk { drive=0 type="auto" file="boot.img" }\n'
                'disk { drive=1 type="auto" file="games.img" }\n')
            for adapter, mode in adapters:
                shutil.copyfile(ROOT / "ref" / boot, work/"boot.img")
                guest = Guest(work, adapter)
                try:
                    for game in (("blackjak",) if adapter == "ega" else GAMES):
                        play(guest, game, mode)
                        print("PASS", system, game, adapter, flush=True)
                finally:
                    guest.close()


if __name__ == "__main__":
    main()
