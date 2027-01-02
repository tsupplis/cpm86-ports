"""Play the native CMD with scripted input (-S), where a dot is a second.
Keys are ignored for a second after a level ends."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

IMAGE = Path(__file__).resolve().with_name("sluice.cmd")
ROW = "." * 10 + "\n"
MAP = 3 * ROW + ".>........\n" + 3 * ROW
ONE = "; one pipe\nlevel 1 10 1 Tiny\n" + MAP
TWO = ONE + "\nlevel 1 10 1 Second\n" + MAP
STRAIGHT = "across"
BAG = ([STRAIGHT] * 3 + ["updown"] * 3 + ["crossing"] * 2 + ["right-down"] * 2 +
       ["left-down"] * 2 + ["up-right"] * 2 + ["up-left"] * 2)


def dealt():
    """The first bag of a scripted game: seed 1, xorshift of 16 bits, Fisher-Yates."""
    state, bag = 1, list(BAG)
    for last in range(len(bag) - 1, 0, -1):
        state ^= state << 7 & 0xffff
        state ^= state >> 9
        state ^= state << 8 & 0xffff
        other = state % (last + 1)
        bag[last], bag[other] = bag[other], bag[last]
    return bag[::-1]


def first_straight():
    """Keys that lay a pipe across right of the source at (1, 3). The pipes
    dealt before it go to the bottom row. The cursor starts at (5, 3)."""
    unused = dealt().index(STRAIGHT)
    return "sss" + " a" * unused + "www" + "a" * (3 - unused) + "d" * (unused - 3) + " "


def run(work, version, *args, keys=""):
    env = dict(os.environ, EMU2_CPM_VER=version, EMU2_CPM_VT52="0")
    return subprocess.run(
        [sys.argv[1], "-c", "8086", str(IMAGE), *args], cwd=work, env=env,
        input=(keys + "\n").encode(), stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT, check=True, timeout=10,
    ).stdout


with tempfile.TemporaryDirectory(prefix="sluice-") as work:
    Path(work, "one.lvl").write_text(ONE)
    Path(work, "two.lvl").write_text(TWO)
    Path(work, "bad.lvl").write_text(ONE.replace(">", "?"))
    Path(work, "dry.lvl").write_text(ONE.replace(">", "."))
    # F saves the ten seconds (50 points). The source and the pipe (10 points)
    # then take 12 ticks each, less than two seconds.
    win = first_straight() + "f.."
    for version in ("2.2", "3.1", "4.1"):
        for option in ("-T", "-M"):
            out = run(work, version, "-S", option, "-F", "one.lvl", keys=win + ".q")
            assert b"Tiny" in out and b"Pipes 00/01" in out and b"Pipes 01/01" in out, out
            assert b"You won the last level!" in out, out
            assert b"Sluice: level 1, score 60." in out, out
            inks = set(re.findall(rb"\x1bj\x1bb(.)\x1bk", out))
            assert bool(inks) == (option == "-T"), out
            print("PASS", version, "external levels", option)
        out = run(work, version, "-S", "-M", "-F", "two.lvl", keys=win + ". " + win + ".q")
        assert b"Second" in out and b"Sluice: level 2, score 120." in out, out
        # Without F the water waits ten seconds, then fills the source and stops.
        out = run(work, version, "-S", "-M", "-F", "one.lvl", keys="." * 10 + "q")
        assert b"Spilled" not in out, out
        out = run(work, version, "-S", "-M", "-F", "one.lvl", keys="." * 12 + "q")
        assert b"Spilled. Space tries again" in out and b"x2" in out, out
        out = run(work, version, "-S", "-M", "-F", "one.lvl", keys="r. r. r.q")
        assert out.count(b"Space tries again") == 2 and b"GAME OVER" in out, out
        # A Space typed as the level ends does not start the next try.
        out = run(work, version, "-S", "-M", "-F", "one.lvl", keys="r  .q")
        assert out.count(b"Pipes 00/01") == 1 and b"x3" in out and b"x1" not in out, out
        assert out.count(b"Space lays") == 1, out
        out = run(work, version, "-S", "-M", "-F", "one.lvl", keys="p" + "." * 20 + "pq")
        assert b"Paused" in out and b"Spilled" not in out, out
        # The bundled levels come from the EXTRA group of the program.
        out = run(work, version, "-S", "-M", keys="q")
        assert b"First Water" in out and b"Level 01" in out, out
        out = run(work, version, "-s", "-m", "12", keys="q")
        assert b"The Works" in out and b"Sluice: level 12, score 0." in out, out
        assert b"no such level" in run(work, version, "-S", "13"), version
        assert b"line 6: unknown symbol" in run(work, version, "-F", "bad.lvl")
        assert b"line 9: a level has one source" in run(work, version, "-F", "dry.lvl")
        assert b"Cannot read the levels" in run(work, version, "-F", "none.lvl")
        assert b"Usage: SLUICE" in run(work, version, "-X")
        rules = subprocess.run([sys.argv[1], str(IMAGE.with_name("slrules.cmd"))],
                               env=dict(os.environ, EMU2_CPM_VER=version),
                               stdin=subprocess.DEVNULL, capture_output=True, timeout=30).stdout
        assert b"PASS rules" in rules, rules
        print("PASS", version, "bundled levels, lives, pause, errors and rules")
