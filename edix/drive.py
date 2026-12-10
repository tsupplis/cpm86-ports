#!/usr/bin/env python3
"""Trace EDIX under emu2. Pass the filename followed by escaped key batches."""
import os
from pathlib import Path
import pty
import subprocess
import sys
import tempfile
import tty

PROGRAM = Path(__file__).with_name("edix.cmd").resolve()


def run(args, keys, wait=1.5):
    """Return console bytes, the end of the first frame, and whether EDIX timed out."""
    master, slave = pty.openpty()
    try:
        # EDIX needs a console. Let emu2 deliver the script on guest keyboard
        # reads so the host terminal cannot consume Ctrl-S or Ctrl-Q.
        tty.setraw(slave)
        with tempfile.NamedTemporaryFile() as script:
            script.write(b"".join(keys))
            script.flush()
            command = ["emu2"]
            if script.tell():
                command.extend(["-s", script.name])
            with subprocess.Popen([*command, str(PROGRAM), *args],
                                  stdin=slave, stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT) as child:
                try:
                    output, _ = child.communicate(timeout=wait)
                    alive = False
                except subprocess.TimeoutExpired:
                    alive = True
                    child.kill()
                    output, _ = child.communicate()
                finally:
                    if child.poll() is None:
                        child.kill()
    finally:
        os.close(slave)
        os.close(master)

    # EDIX completes the startup frame by showing the caret after the key hint.
    hint = output.find(b"Ctrl-Q Quit")
    mark = output.find(b"\x1bm", hint) if hint >= 0 else -1
    return output, mark + 2 if mark >= 0 else 0, alive


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit("usage: drive.py filename [escaped-key-batch ...]")
    keys = [key.encode().decode("unicode_escape").encode("latin1") for key in sys.argv[2:]]
    out, mark, alive = run([sys.argv[1]], keys)
    print("first frame complete:", bool(mark), "still running at timeout:", alive)
    print("bytes total:", len(out), "after first frame:", len(out) - mark)
    print("tail:", repr(out[-80:]))
