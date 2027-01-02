"""Monitor and keyboard interface for the repository’s disposable PCE guests."""
import os
import pty
import re
import select
import subprocess
import time

KEYS = {"?": "+shift slash -shift", " ": "space", "-": "minus", ":": "+shift semicolon -shift", ".": "period", "\n": "return"}


# PCE ignores normal stop requests and, once alone, runs at full speed forever.
# This watcher reads a pipe that only the starting script holds open. The read
# ends when that script does, even if it is killed.
WATCHER = """read line
case $(ps -o command= -p $1) in *pce-ibmpc*) kill -9 $1;; esac"""


# PCE waits here until its watcher runs, or ends when the script does.
GATE = 'read go <&%d && exec %d<&- "$@"'


def start_pce(config, adapter, **options):
    """Start PCE. It cannot outlive this script, however the script ends."""
    gate, opener = os.pipe()
    try:
        process = subprocess.Popen(
            ["/bin/sh", "-c", GATE % (gate, gate), "gate", "pce-ibmpc", "-c", str(config), "-t", "null", "-g", adapter],
            # PCE's line editor adds escape codes to the prompt on other terminals.
            env=dict(os.environ, TERM="dumb"),
            pass_fds=[gate],
            **options,
        )
        process.watcher = subprocess.Popen(
            ["/bin/sh", "-c", WATCHER, "watcher", str(process.pid)],
            stdin=subprocess.PIPE,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            # A signal for the script's process group must not stop the watcher.
            start_new_session=True,
        )
        os.write(opener, b"go\n")
    finally:
        os.close(gate)
        os.close(opener)
    return process


class Guest:
    """Advance the monitor in bounded chunks and gate input on guest screen text."""

    def __init__(self, work, adapter="vga"):
        self.text_segment = "b000" if adapter in ("mda", "hgc") else "b800"
        self.work = work
        self.master, self.slave = pty.openpty()
        self.process = start_pce(
            "test.cfg",
            adapter,
            cwd=work,
            stdin=self.slave,
            stdout=self.slave,
            stderr=self.slave,
        )

    def close(self):
        if self.process.poll() is None:
            self.process.kill()
        self.process.wait()
        os.close(self.master)
        os.close(self.slave)

    def monitor(self, command=None):
        # CPU status output also contains lines of dashes. A short PTY
        # read ending on the first dash can look exactly like the prompt.
        # Queue a read-only monitor query after each command and wait for
        # its result. PCE executes both in order, even during startup.
        request = (command + "\n" if command else "") + "m disk.id\n"
        os.write(self.master, request.encode())
        data = bytearray()
        deadline = time.monotonic() + 15
        while not re.search(rb"current disk id is [0-9]+\r?\n-\Z", data):
            wait = deadline - time.monotonic()
            if wait <= 0 or not select.select([self.master], [], [], wait)[0]:
                raise RuntimeError(command, data[-300:])
            data.extend(os.read(self.master, 65536))
        return bytes(data)

    def eject(self, drive):
        # PCE holds the writable floppy in memory. Confirm that the monitor
        # handled this ejection before terminating it and inspecting the image.
        reply = self.monitor(f"m disk.eject {drive}")
        if f"ejecting disk {drive}".encode() not in reply or b"***" in reply:
            raise RuntimeError(f"Failed to eject drive {drive}", reply)

    def cursor(self, cycles=2000):
        """Run briefly, then return the BIOS cursor column, row and shape of page 0."""
        self.monitor(f"c {cycles}")
        self.monitor("save shape.bin bin 40:50 12")
        data = (self.work / "shape.bin").read_bytes()
        return data[0], data[1], int.from_bytes(data[16:18], "little")

    def screen(self):
        self.monitor(f"save screen.bin bin {self.text_segment}:0 fa0")
        chars = (self.work / "screen.bin").read_bytes()[::2].decode("cp437")
        return "\n".join(chars[i : i + 80].rstrip() for i in range(0, len(chars), 80))

    def until(self, pattern):
        for _ in range(90):
            self.monitor("c 500000")
            screen = self.screen()
            if re.search(pattern, screen, re.MULTILINE):
                return screen
        raise AssertionError((pattern, screen))

    def type(self, keys):
        for char in keys:
            self.monitor("key " + KEYS.get(char, char))
            self.monitor("c 20000")
