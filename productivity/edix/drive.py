#!/usr/bin/env python3
"""Trace EDIX under emu2. Pass the filename followed by escaped key batches."""
import fcntl
import os
from pathlib import Path
import pty
import select
import subprocess
import sys
import termios
import time
import tty

PROGRAM = Path(__file__).with_name("edix.cmd").resolve()


def attach_console():
    os.setsid()
    fcntl.ioctl(0, termios.TIOCSCTTY, 0)


def first_frame(child, timeout):
    """The hint and visible caret delimit EDIX's first complete frame."""
    output = bytearray()
    deadline = time.monotonic() + timeout
    while True:
        wait = max(0, deadline - time.monotonic())
        if not select.select([child.stdout], [], [], wait)[0]:
            raise TimeoutError(f"EDIX startup: {bytes(output[-160:])!r}")
        chunk = os.read(child.stdout.fileno(), 8192)
        if not chunk:
            return bytes(output), 0
        output.extend(chunk)
        hint = output.find(b"Ctrl-Q Quit")
        end = output.find(b"\x1bm", hint) if hint >= 0 else -1
        if end >= 0:
            return bytes(output), end + 2


def capture(program, args, folder=None, env=None, keys=None, timeout=12, trace=False):
    """Run a diagnostic to exit, or deliver editor keys after its first frame."""
    master, slave = pty.openpty()
    try:
        tty.setraw(slave)
        attrs = termios.tcgetattr(slave)
        attrs[6][termios.VMIN] = 0
        termios.tcsetattr(slave, termios.TCSANOW, attrs)
        with subprocess.Popen(["emu2", str(program), *args], cwd=folder, env=env,
                              stdin=slave, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              preexec_fn=attach_console) as child:
            output, mark = b"", 0
            try:
                if keys is not None:
                    output, mark = first_frame(child, timeout)
                    if mark and keys:
                        os.write(master, keys)
                    elif mark and trace:
                        return output, mark, True
                try:
                    tail, _ = child.communicate(timeout=timeout)
                except subprocess.TimeoutExpired:
                    if not trace:
                        raise
                    child.kill()
                    tail, _ = child.communicate()
                    return output + tail, mark, True
                if child.returncode:
                    raise RuntimeError(f"{program.name} exited {child.returncode}: {(output + tail)[-300:]!r}")
                return output + tail, mark, False
            finally:
                if child.poll() is None:
                    child.kill()
                    child.wait()
    finally:
        os.close(slave)
        os.close(master)


def run(args, keys, wait=1.5):
    return capture(PROGRAM, args, keys=b"".join(keys), timeout=wait, trace=True)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit("usage: drive.py filename [escaped-key-batch ...]")
    keys = [key.encode().decode("unicode_escape").encode("latin1") for key in sys.argv[2:]]
    out, mark, alive = run([sys.argv[1]], keys)
    print("first frame complete:", bool(mark), "still running at capture:", alive)
    print("bytes total:", len(out), "after first frame:", len(out) - mark)
    print("tail:", repr(out[-80:]))
