"""Start the native CMD where it cannot play: emu2 has no display adapter
and no clock. The game itself runs in tools/test-games-pce.py. The rules
need neither, so their test runs here with the target's arithmetic."""
import os
from pathlib import Path
import subprocess
import sys

IMAGE = Path(__file__).resolve().with_name("rubble.cmd")


def run(version, *args, image=IMAGE):
    env = dict(os.environ, EMU2_CPM_VER=version, EMU2_CPM_VT52="0")
    done = subprocess.run(
        [sys.argv[1], "-c", "8086", str(image), *args], env=env, input=b"q\n",
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=10,
    )
    return done.stdout


for version in ("2.2", "3.1", "4.1"):
    assert b"Usage: RUBBLE [-L|-LL|-C]" in run(version, "-X")
    assert b"Usage: RUBBLE [-L|-LL|-C]" in run(version, "-l", "-c")
    print("PASS", version, "options")
# Concurrent CP/M-86 without the graphics XIOS.
for args in ((), ("-c",), ("-l",), ("-LL",)):
    assert b"Rubble needs a graphics display." in run("3.1", *args), args
print("PASS 3.1 no display")
assert b"PASS rubble rules" in run("2.2", image=IMAGE.with_name("rbrules.cmd"))
print("PASS 2.2 rules on the target")
