"""Play the native CMD with scripted input, one key per step (-S)."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

IMAGE = Path(__file__).resolve().with_name("rock.cmd")
BLANK_ROWS = "\n" * 19
# Two steps to the right: a gem (10 points), then the exit with 298 of the
# 300 steps left, which count as 50 seconds. The score is 60.
TINY = "; one room\ncave 1 50 Tiny\n@*X\n" + BLANK_ROWS
# Seven steps: a gem, then the exit with 293 steps left, or 49 seconds.
# The wall keeps the gem from falling.
HALL = "cave 1 50 Hall\n@.....*X\n########\n"


def run(work, version, *args, keys=""):
    env = dict(os.environ, EMU2_CPM_VER=version, EMU2_CPM_VT52="0")
    return subprocess.run(
        [sys.argv[1], "-c", "8086", str(IMAGE), *args], cwd=work, env=env,
        input=(keys + "\n").encode(), stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT, check=True, timeout=10,
    ).stdout


with tempfile.TemporaryDirectory(prefix="rock-") as work:
    Path(work, "tiny.cav").write_text(TINY)
    Path(work, "hall.cav").write_text(HALL)
    Path(work, "bad.cav").write_text("cave 1 50 Bad\n@?X\n" + BLANK_ROWS)
    Path(work, "two.cav").write_text("cave 1 50 Two\n@@X\n" + BLANK_ROWS)
    for version in ("2.2", "3.1", "4.1"):
        for option in ("-T", "-M"):
            out = run(work, version, "-S", option, "-F", "tiny.cav", keys="ddq")
            assert b"Tiny" in out and b"Gems 00/01" in out, out
            assert b"You cleared the last cave!" in out, out
            assert b"Rock: cave 1, score 60." in out, out
            inks = set(re.findall(rb"\x1bj\x1bb(.)\x1bk", out))
            assert bool(inks) == (option == "-T"), out
            print("PASS", version, "external caves", option)
        # The bundled caves come from the EXTRA group of the program.
        out = run(work, version, "-S", "-M", keys="q")
        assert b"First Light" in out and b"Cave 01" in out, out
        out = run(work, version, "-s", "-m", "15", keys="q")
        assert b"Mother Lode" in out and b"Rock: cave 15, score 0." in out, out
        assert b"no such cave" in run(work, version, "-S", "16"), version
        out = run(work, version, "-S", "-M", "-F", "tiny.cav", keys="r r rq")
        assert out.count(b"Space tries again") == 2 and b"GAME OVER" in out, out
        # A shifted key runs on through the steps without a key.
        out = run(work, version, "-S", "-M", "-F", "hall.cav", keys="D......q")
        assert b"Rock: cave 1, score 59." in out, out
        out = run(work, version, "-S", "-M", "-F", "hall.cav", keys="Dd.....q")
        assert b"Rock: cave 1, score 0." in out, out
        # Points stay when the miner gives up.
        out = run(work, version, "-S", "-M", "-F", "tiny.cav", keys="drq")
        assert b"Rock: cave 1, score 10." in out, out
        assert b"line 2: unknown symbol" in run(work, version, "-F", "bad.cav")
        assert b"line 21: the cave needs one miner" in run(work, version, "-F", "two.cav")
        assert b"Cannot read the caves" in run(work, version, "-F", "none.cav")
        assert b"Usage: ROCK" in run(work, version, "-X")
        print("PASS", version, "bundled caves, running, lives and errors")
