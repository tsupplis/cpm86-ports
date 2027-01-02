"""Check the shipped games' default displays on actual PCE video adapters."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from pceguest import Guest

ROOT = Path(__file__).resolve().parents[1]
GAMES = ("sokoban", "foundry", "blackjak", "rock", "sluice")
PROMPT = r"^\s*(?:0)?A>\s*$"


def run(*args):
    subprocess.run(args, cwd=ROOT, check=True, timeout=30)


def memory(guest, address, size):
    guest.monitor(f"save sample.bin bin {address} {size:x}")
    return (guest.work / "sample.bin").read_bytes()


def region(guest, mode, x, y, width, height):
    """Read byte-aligned cells. CGA interleaves rows, EGA reads one plane."""
    segment, stride, pixels = {
        4: ("b800", 80, 4), 13: ("a000", 40, 8), 16: ("a000", 80, 8),
        19: ("a000", 320, 1)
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


def ladder_arrows(guest):
    """Match the player tile in VGA plane 0 as real cursor keys move it."""
    guest.until(PROMPT)
    guest.type("b:ladder\n")
    until(guest, "Ladder VGA mode", lambda: memory(guest, "40:49", 1) == b"\x0e")
    until(guest, "Ladder controls", lambda: any(memory(guest, "a000:3c00", 640)))

    def tile(x, y):
        # The map starts 16 scanlines down. An 8-pixel tile spans one
        # byte on each of eight scanlines in a 640-pixel VGA plane.
        offset = (16 + 8*y)*80 + x
        return memory(guest, f"a000:{offset:x}", 561)[::80]

    player = tile(5, 18)
    assert any(player), "empty Ladder starting tile"
    def wait_player(x, y, limit=400):
        for _ in range(limit):
            # Sample between movement ticks to see intermediate jump positions.
            guest.monitor("c 20000")
            if tile(x, y) == player:
                return
        raise AssertionError(f"Ladder player never reached ({x}, {y})")

    guest.monitor("key right")
    wait_player(7, 18)
    guest.monitor("key left")
    wait_player(5, 18)
    guest.monitor("key right")
    wait_player(10, 18)
    # Turn and jump before the next game tick. The first airborne cell
    # distinguishes a left jump from a standing jump or the old rightward run.
    guest.type("k ")
    wait_player(9, 17)
    wait_player(4, 18, 800)
    guest.monitor("key right")
    wait_player(57, 18, 4500)
    guest.monitor("c 2000000")
    assert tile(57, 18) == player, "Ladder runner passed the ladder without stopping"
    guest.monitor("key up")
    wait_player(57, 16)
    guest.monitor("key down")
    wait_player(57, 17)
    guest.type("x")
    guest.monitor("c 2000000")
    assert tile(57, 17) == player, "Ladder X did not stop the descent"
    guest.type("q")
    guest.until(PROMPT)


def play(guest, game, mode):
    guest.until(PROMPT)
    guest.type("b:" + game + "\n")
    if mode == 7:
        guest.until({"sokoban": "(?i)packets:", "foundry": "INCOMING",
                     "blackjak": "7777 shuffle", "rock": "First Light",
                     "sluice": "First Water"}[game])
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
        elif game == "rock":
            # The score is the last field of the status line to be drawn.
            until(guest, "Rock score", lambda: any(region(guest, mode, 272, 0, 48, 8)))
            cave = region(guest, mode, 0, 8, 320, 176)
            assert len(set(cave)) > 2, "Rock cave is not drawn"
            guest.type("q")
        elif game == "sluice":
            until(guest, "Sluice score", lambda: any(region(guest, mode, 272, 0, 48, 8)))
            # Pipes are grey, which the one EGA plane read shows; the ground is not.
            assert any(region(guest, mode, 16, 152, 24, 24)), "Sluice queue is not drawn"
            middle = lambda: region(guest, mode, 184, 80, 24, 24)
            ground = middle()
            guest.type(" ")
            until(guest, "Sluice pipe", lambda: middle() != ground)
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


def spacewar(guest, mode, lowest):
    """Without stars and gravity only the keys change the needle's corner."""
    guest.until(PROMPT)
    guest.type("b:spacewar -w 46\n")
    if mode == 7:
        guest.until("Spacewar needs a graphics display")
        guest.until(PROMPT)
        return

    def corner():
        # The needle starts a quarter of the square up and right of the middle.
        if mode == 16:
            return region(guest, mode, 384, 43, 128, 88)
        return region(guest, mode, 192, 25, 64, 50)

    until(guest, f"Spacewar: expected BIOS mode {mode:02x}",
          lambda: memory(guest, "40:49", 1) == bytes([mode]))
    until(guest, "Spacewar needle", lambda: any(corner()))
    still = corner()
    guest.monitor("c 2000000")
    assert corner() == still, "Spacewar needle moves by itself"
    guest.type("a")
    until(guest, "Spacewar turn", lambda: corner() != still)
    guest.type("x")
    until(guest, "Spacewar hyperspace", lambda: not any(corner()))
    guest.type("q")
    guest.until("Spacewar: needle 0, wedge 0")
    # The lower resolutions: 640 x 200, then 320 x 200 as VGA or EGA has it.
    for option, coarse in (("-l", 14), ("-ll", lowest)):
        if mode != 16:
            break
        guest.until(PROMPT)
        guest.type("b:spacewar " + option + "\n")
        until(guest, f"Spacewar {option}: expected BIOS mode {coarse:02x}",
              lambda: memory(guest, "40:49", 1) == bytes([coarse]))
        guest.type("q")
        guest.until("Spacewar: needle 0, wedge 0")
    guest.until(PROMPT)


def rubble(guest, mode, lowest):
    """The ship waits in the middle; a turn changes it and Q ends the game."""
    guest.until(PROMPT)
    guest.type("b:rubble\n")
    if mode == 7:
        guest.until("Rubble needs a graphics display")
        guest.until(PROMPT)
        return

    def middle():
        if mode == 16:
            return region(guest, mode, 288, 160, 64, 48)
        return region(guest, mode, 144, 88, 32, 24)

    until(guest, f"Rubble: expected BIOS mode {mode:02x}",
          lambda: memory(guest, "40:49", 1) == bytes([mode]))
    until(guest, "Rubble ship", lambda: any(middle()))
    until(guest, "Rubble status line", lambda: any(region(guest, mode, 0, 0, 56, 8)))
    still = middle()
    guest.type("a")
    until(guest, "Rubble turn", lambda: middle() != still)
    guest.type("q")
    guest.until("Rubble: wave 1, score 0")
    # The lower resolutions: 640 x 200, then 320 x 200 as VGA or EGA has it.
    for option, coarse in (("-l", 14), ("-ll", lowest)):
        if mode != 16:
            break
        guest.until(PROMPT)
        guest.type("b:rubble " + option + "\n")
        until(guest, f"Rubble {option}: expected BIOS mode {coarse:02x}",
              lambda: memory(guest, "40:49", 1) == bytes([coarse]))
        guest.type("q")
        guest.until("Rubble: wave 1, score 0")
    guest.until(PROMPT)


def trek(guest, mode):
    """The graphics screen asks on its prompt row; the terminal where there is none."""
    guest.until(PROMPT)
    guest.type("b:trek\n")
    if mode == 7:
        guest.until("random number")
        guest.type("1\n")
        guest.until(r"Command\?")
        guest.monitor("key +ctrl z -ctrl")
        guest.type("\n")
        guest.until(PROMPT)
        return
    until(guest, f"Trek: expected BIOS mode {mode:02x}",
          lambda: memory(guest, "40:49", 1) == bytes([mode]))
    # The regions hold white or grey, which the one EGA plane read shows:
    # the last gauge label, then the Enterprise, then the energy.
    until(guest, "Trek gauge labels", lambda: any(region(guest, mode, 176, 80, 64, 8)))
    assert not any(region(guest, mode, 16, 16, 120, 120)), "Trek sector before the game"
    guest.type("1\n")
    until(guest, "Trek sector", lambda: any(region(guest, mode, 16, 16, 120, 120)))
    until(guest, "Trek energy", lambda: any(region(guest, mode, 256, 56, 32, 8)))
    guest.monitor("c 2000000")
    guest.monitor("key esc")
    guest.until(PROMPT)


def hercules(guest):
    """Each game draws on the graphics page, past the 4000 bytes of the text screen."""
    page = lambda: memory(guest, "b000:2000", 0x2000)
    for command, leave in (("blackjak", "esc"), ("trek", "esc"),
                           ("spacewar -w 46", "q"), ("rubble", "q")):
        guest.until(PROMPT)
        before = page()
        guest.type("b:" + command + "\n")
        until(guest, command + ": nothing drawn on the Hercules page", lambda: page() != before)
        guest.monitor("c 4000000")
        guest.monitor("key " + leave)
        guest.until(PROMPT)
        print("PASS cpm86", command.split()[0], "hgc", flush=True)


def main():
    with tempfile.TemporaryDirectory(prefix="ports-games-") as tmp:
        work = Path(tmp)
        shutil.copytree(ROOT / "rom", work / "rom")
        logical = work / "logical.img"
        run(sys.executable, "tools/pack_floppy_320.py", logical, "--format", "cpm86-320",
            "--boot", "ref/bootsect.bin", "--loader", "ref/loader.bin")
        run("cpmcp", "-f", "cpm86-320", logical,
            *(ROOT/"games"/g/(g+".cmd")
              for g in (*GAMES, "ladder", "spacewar", "rubble", "trek")), "0:")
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
                    if adapter == "vga":
                        ladder_arrows(guest)
                        print("PASS", system, "ladder arrows and stop", flush=True)
                    for game in (("blackjak", "rock", "sluice") if adapter == "ega" else GAMES):
                        play(guest, game, mode)
                        print("PASS", system, game, adapter, flush=True)
                    # VGA and EGA start in 640 x 350; their 320 x 200 mode is the lowest.
                    highest = 16 if mode in (19, 13) else mode
                    spacewar(guest, highest, mode)
                    print("PASS", system, "spacewar", adapter, flush=True)
                    rubble(guest, highest, mode)
                    print("PASS", system, "rubble", adapter, flush=True)
                    trek(guest, mode)
                    print("PASS", system, "trek", adapter, flush=True)
                finally:
                    guest.close()
            if system == "cpm86":
                shutil.copyfile(ROOT / "ref" / boot, work/"boot.img")
                guest = Guest(work, "hgc")
                try:
                    hercules(guest)
                finally:
                    guest.close()


if __name__ == "__main__":
    main()
