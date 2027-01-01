"""Start the native CMD where it cannot play: emu2 has no display adapter
and no clock. The game itself runs in tools/test-games-pce.py. The rules
need neither, so their test runs here with the target's arithmetic."""
import os
from pathlib import Path
import subprocess
import sys

IMAGE = Path(__file__).resolve().with_name("spacewar.cmd")


def run(version, *args, image=IMAGE, timeout=10):
    env = dict(os.environ, EMU2_CPM_VER=version, EMU2_CPM_VT52="0")
    done = subprocess.run(
        [sys.argv[1], "-c", "8086", str(image), *args], env=env, input=b"q\n",
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout,
    )
    return done.stdout


for version in ("2.2", "3.1", "4.1"):
    assert b"Usage: SPACEWAR [-L|-LL|-C] [-W switches]" in run(version, "-X")
    assert b"Usage: SPACEWAR" in run(version, "-W", "7")
    assert b"Usage: SPACEWAR" in run(version, "-W")
    assert b"Usage: SPACEWAR" in run(version, "-LLL")
    print("PASS", version, "options")
# Concurrent CP/M-86 without the graphics XIOS.
for args in ((), ("-c",), ("-l",), ("-LL",), ("-w", "125")):
    assert b"Spacewar needs a graphics display." in run("3.1", *args), args
print("PASS 3.1 no display")
assert b"PASS spacewar rules" in run("2.2", image=IMAGE.with_name("swrules.cmd"), timeout=60)
print("PASS 2.2 rules on the target")
