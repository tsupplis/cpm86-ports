"""Exercise the shipped Adventure program with a private copy of its world data."""
from pathlib import Path
import shutil
import subprocess
import tempfile

port = Path(__file__).resolve().parent
commands = (
    b"no\ninventory\nbuilding\ntake keys\ntake keys\nINVENTORY\n"
    b"pillow\ndrop keys\ndrop keys\ninven\nquit\nyes\n"
)
expected = (
    "Would you like instructions?",
    "You're not carrying anything.",
    "You are inside a building",
    "There are some keys on the ground here.",
    "You are already carrying it!",
    "You are currently holding the following:",
    "Set of keys",
    "I see no pillow here",
    "You aren't carrying it!",
    "You're not carrying anything.",
    "Do you really want to quit now?",
    "out of a possible 350 using 10 turns.",
)

with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    shutil.copyfile(port / "advent.dat", work / "advent.dat")
    result = subprocess.run(
        ["emu2", str(port / "advent.cmd")], cwd=work, input=commands,
        capture_output=True, check=True, timeout=10,
    )
    transcript = result.stdout.decode("ascii", errors="replace")
    offset = 0
    for message in expected:
        found = transcript.find(message, offset)
        if found < 0:
            raise AssertionError(f"Missing or out-of-order response {message!r}\n{transcript}")
        offset = found + len(message)

print("ADVENT: movement, inventory, taking and dropping keys, and confirmed quit passed")
