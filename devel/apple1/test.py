"""Check the 6502 and complete Apple 1 sessions under emu2."""
from concurrent.futures import ThreadPoolExecutor
import fcntl
import os
from pathlib import Path
import pty
import re
import select
import shutil
import subprocess
import tempfile
import termios
import time
import tty

ROOT = Path(__file__).resolve().parent
ROWS, COLUMNS, LEFT, WIDTH = 24, 80, 20, 40
RESET, CLEAR, EXIT = '\x12', '\x0c', '\x18'
# Cursor address, other escape sequence, or one character.
TOKEN = re.compile(rb'\x1bY(.)(.)|(\x1b[^Y])|([^\x1b])', re.S)


class Apple1:
    """One emulator session. lines() is the 40-column screen."""

    def __init__(self, *names, text=None):
        self.folder = tempfile.TemporaryDirectory()
        work = Path(self.folder.name)
        shutil.copy(ROOT / 'apple1.cmd', work)
        for name in names:
            shutil.copy(ROOT / 'samples' / name, work)
        if text is not None:
            names = ('test.woz',)
            (work / 'test.woz').write_bytes(text)
        self.cells = [[' '] * COLUMNS for _ in range(ROWS)]
        self.row = self.column = 0
        self.pending = b''
        self.master, slave = pty.openpty()
        tty.setraw(slave)
        # A keyboard poll must return at once on an idle terminal.
        attrs = termios.tcgetattr(slave)
        attrs[6][termios.VMIN] = 0
        termios.tcsetattr(slave, termios.TCSANOW, attrs)

        def attach_console():
            os.setsid()
            fcntl.ioctl(0, termios.TIOCSCTTY, 0)

        self.process = subprocess.Popen(
            ['emu2', 'apple1.cmd', *names], cwd=work, stdin=slave,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            preexec_fn=attach_console)
        os.close(slave)

    def __enter__(self):
        return self

    def __exit__(self, *error):
        if self.process.poll() is None:
            self.process.kill()
        self.process.wait()
        self.process.stdout.close()
        os.close(self.master)
        self.folder.cleanup()

    def draw(self, data):
        data = self.pending + data
        end = 0
        for match in TOKEN.finditer(data):
            if match.start() != end:
                break
            end = match.end()
            y, x, _, char = match.groups()
            if y:
                self.row, self.column = y[0] - 32, x[0] - 32
            elif char and char >= b' ':
                self.cells[self.row][self.column] = char.decode('latin1')
                self.column = min(self.column + 1, COLUMNS - 1)
        self.pending = data[end:]

    def lines(self):
        return [''.join(row[LEFT:LEFT + WIDTH]).rstrip() for row in self.cells]

    def until(self, *wanted):
        """Wait until these lines follow each other on the screen."""
        deadline = time.monotonic() + 20
        while True:
            lines = self.lines()
            if any(lines[i:i + len(wanted)] == list(wanted) for i in range(ROWS)):
                return lines
            wait = deadline - time.monotonic()
            ready = select.select([self.process.stdout], [], [], max(0, wait))[0]
            data = os.read(self.process.stdout.fileno(), 65536) if ready else b''
            assert data, ('missing', wanted, lines)
            self.draw(data)

    def type(self, text):
        """Type at a human pace: the Apple 1 holds one key."""
        for char in text:
            os.write(self.master, char.encode())
            time.sleep(0.03)

    def leave(self):
        self.type(EXIT)
        self.process.stdout.read()
        assert self.process.wait(timeout=10) == 0


def check_cpu():
    with tempfile.TemporaryDirectory() as folder:
        for name in ('cputest.cmd', 'functest.woz'):
            shutil.copy(ROOT / name, folder)
        done = subprocess.run(['emu2', 'cputest.cmd', 'functest.woz'], cwd=folder,
                              stdin=subprocess.DEVNULL, capture_output=True, timeout=100)
    text = (done.stdout + done.stderr).decode('latin1')
    assert '6502 functional test passed' in text, text
    return '6502 functional test'


def check_monitor():
    with Apple1() as apple:
        apple.until('\\')
        apple.type('ff00.ff0f\r')
        # The listing in the Apple-1 Operation Manual.
        apple.until('FF00.FF0F', '', 'FF00: D8 58 A0 7F 8C 12 D0 A9',
                    'FF08: A7 8D 11 D0 8D 13 D0 C9')
        apple.type('300: 1 2\r300.301\r')
        apple.until('0300: 01 02')
        # Rubout shows as _ and removes the last digit.
        apple.type(CLEAR + '302\b1\r')
        apple.until('302_1', '', '0301: 02')
        assert '\\' not in apple.lines()
        # A key outside ASCII does nothing.
        apple.type('30\xe90\r')
        apple.until('300', '', '0300: 01')
        apple.type(RESET)
        apple.until('\\')
        apple.leave()
    return 'monitor: dump, store, rubout, clear and reset'


def check_tape():
    with Apple1('hello.woz') as apple:
        apple.until('280R', '', '0280: A2HELLO, WORLD!')
        # The program returns to the monitor, which takes the next command.
        apple.type('290\r')
        apple.until('290', '', '0290: C8')
        apple.leave()
    return 'tape: machine code loads and runs'


def check_basic():
    with Apple1('e.bas') as apple:
        apple.until('271828182845904523536028747', 'DONE')
        apple.leave()
    return 'BASIC: digits of e from a listing'


def check_game():
    with Apple1('guess.bas') as apple:
        apple.until('GUESS MY NUMBER, 1 TO 100')
        apple.until('?')
        apple.type('0\r')
        apple.until('?0', 'TOO LOW')
        apple.type('101\r')
        apple.until('?101', 'TOO HIGH')
        # The warm start keeps the listing.
        apple.type(RESET + 'e2b3r\r' + CLEAR + 'list 90\r')
        apple.until('   90 END')
        apple.leave()
    return 'BASIC: keyboard input after the tape, warm start'


def check_memory():
    with Apple1(text=b'E000R\r\nHIMEM=16384\r\n10 DIM A(3000)\r\n'
                     b'20 A(3000)=7\r\n30 PRINT A(3000)*6\r\n40 END\r\nRUN\r\n') as apple:
        apple.until('>RUN', '42')
        apple.leave()
    return 'BASIC: 16K of memory'


def check_high_bits():
    """WordStar sets bit 7 of some characters. B7 is a 7."""
    with Apple1(text=b'E000R\r\n10 PRINT 6*\xb7\r\n20 END\r\nRUN\r\n') as apple:
        apple.until('>RUN', '42')
        apple.leave()
    return 'listing with bit 7 set'


def check_reset_loop():
    """Reset must work while a program runs without reading the keyboard."""
    with Apple1(text=b'300: 4C 00 03\r\n300R\r\n') as apple:
        apple.until('0300: 4C')
        apple.type('A' + RESET)
        apple.until('0300: 4C\\')
        apple.leave()
    return 'reset stops a runaway program'


def check_reset_tape():
    """Reset also stops the file, so that the monitor does not receive it."""
    with Apple1(text=b'E000R\r\n' + b'10 REM\r\n' * 2000) as apple:
        apple.until('>10 REM', '>10 REM')
        apple.type(RESET + CLEAR + 'FF00\r')
        apple.until('FF00', '', 'FF00: D8')
        apple.leave()
    return 'reset stops the file'


def check_arguments():
    with Apple1(text=b'') as apple:
        apple.until('\\')
        apple.leave()
    done = subprocess.run(['emu2', str(ROOT / 'apple1.cmd'), 'missing.bas'],
                          stdin=subprocess.DEVNULL, capture_output=True, timeout=10)
    assert b'cannot open' in (done.stdout + done.stderr).lower(), done
    return 'empty and missing files'


CHECKS = (check_cpu, check_monitor, check_tape, check_basic, check_game, check_memory,
          check_high_bits, check_reset_loop,
          check_reset_tape, check_arguments)

with ThreadPoolExecutor(4) as pool:
    for result in [pool.submit(check) for check in CHECKS]:
        print('PASS', result.result(), flush=True)
