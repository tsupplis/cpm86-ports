"""Exercise the shipped CMD in a disposable CP/M drive."""

from pathlib import Path
import re
import fcntl
import os
import pty
import subprocess
import select
import time
import termios
import tty
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from vt52 import screens

cmd = Path(__file__).resolve().with_name("agenda.cmd")


def read_until(proc, marker):
    output = bytearray()
    deadline = time.monotonic() + 10
    while not re.search(marker, output):
        wait = max(0, deadline - time.monotonic())
        assert select.select([proc.stdout], [], [], wait)[0], (marker, output[-200:])
        chunk = os.read(proc.stdout.fileno(), 8192)
        assert chunk, ("guest exited before", marker, output[-200:])
        output.extend(chunk)
    return bytes(output)


def attach_keyboard():
    # emu2 opens /dev/tty for keyboard input, including scripted keystrokes.
    os.setsid()
    fcntl.ioctl(0, termios.TIOCSCTTY, 0)


READY = b"Ready\x1bbG\x1bc@\x1b[em]"


def run(folder, commands, *args, after_load=None, steps=()):
    master, slave = pty.openpty()
    try:
        tty.setraw(slave)
        # Match the guest console's no-key poll even before emu2 sets raw mode.
        attrs = termios.tcgetattr(slave)
        attrs[6][termios.VMIN] = 0
        termios.tcsetattr(slave, termios.TCSANOW, attrs)
        with subprocess.Popen(
            ["emu2", str(cmd), *args], cwd=folder, stdin=slave,
            preexec_fn=attach_keyboard, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        ) as proc:
            try:
                output = read_until(proc, READY)
                if after_load:
                    after_load()
                # Wait for the specified screen transition between distinct keypresses.
                for keys, marker in steps:
                    os.write(master, keys.replace("\n", "\r").encode())
                    output += read_until(proc, marker)
                os.write(master, commands.replace("\n", "\r").encode())
                tail, err = proc.communicate(timeout=20)
                assert proc.returncode == 0, err
                return output + tail
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
    finally:
        os.close(slave)
        os.close(master)


def contents(path):
    return path.read_bytes().split(b"\x1a", 1)[0]


def native(*records):
    return "\r\n".join(("AGENDA 1", *records, "END", "")).encode()


def check_round_trip(root):
    keys = ("/2024-02-29\na09:30\nReview\nr2024-03-01\n\n"
            "t1\nCall office\n nMinutes\nsPLAN.AGD\nq")
    out = run(root, keys)
    assert b"Thursday  2024-02-29" in out and b"Saved" in out
    expected = native("2024-03-01 A 09:30 Review", "2024-03-01 N ----- Minutes",
                      "2024-03-01 T 11--- Call office")
    assert contents(root / "plan.agd") == expected
    out = run(root, "deDAY.TXT\nwCOPY.AGD\nq", "PLAN.AGD")
    assert contents(root / "copy.agd") == expected
    schedule = contents(root / "day.txt")
    assert schedule == (b"Friday  2024-03-01\r\n\r\n09:30   Review\r\n"
                        b"Note    Minutes\r\n[X] P1  Call office\r\n")
    for line in schedule.splitlines():
        assert line in out


def check_dates(root):
    from datetime import date
    days = ("Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday")
    for value in ("0001-01-01", "1900-03-01", "1984-02-29", "2000-02-29",
                  "2100-03-01", "9999-12-31"):
        out = run(root, "/" + value + "\nq")
        weekday = days[date.fromisoformat(value).weekday()]
        assert (weekday + "  " + value).encode() in out
    for value in ("0000-01-01", "1900-02-29", "2100-02-29", "2026-04-31",
                  "2024-00-01", "2024-13-01", "2024-AB-01"):
        assert b"Invalid date" in run(root, "/" + value + "\nq")
    out = run(root, "/2024-12-30\njkq")
    assert b"Monday  2025-01-06" in out and b"Monday  2024-12-30" in out


def check_edits(root):
    for time in ("24:00", "12:60"):
        assert b"Invalid time" in run(root, "a" + time + "\nq")
    out = run(root, "/2025-01-01\nt4\nnFirst\nnSecond\n"
              "xyzk\n!\nsEDIT.AGD\nzsq")
    assert b"Use priority" in out
    assert any("First!" in screen.text[3] for screen in screens(out))
    assert b"Deleted" in out
    assert contents(root / "edit.agd") == native("2025-01-01 N ----- First",
                                               "2025-01-01 N ----- Second")
    # Deliver Esc on its own, then wait for the command loop before Quit.
    out = run(root, "wSAME.AGD\nq", "EDIT.AGD",
              steps=[("d", READY), ("\nChanged\x1b", READY)])
    assert b"Discard unsaved" not in out
    assert contents(root / "same.agd") == contents(root / "edit.agd")
    out = run(root, "d\n\nqy", "EDIT.AGD")
    assert b"Discard unsaved" not in out
    run(root, "nThird\n\n\nzwUNDO.AGD\nq", "EDIT.AGD")
    assert contents(root / "undo.agd") == contents(root / "edit.agd")


def check_tasks(root):
    keys = ("/2026-12-31\nt3\nLast\nt1\nFirst\nt2\nMiddle\n"
            "v r2027-01-01\nfLAST\ngsLIST.AGD\nq")
    out = run(root, keys)
    assert b"Found - G for next" in out
    assert contents(root / "list.agd") == native(
        "2026-12-31 T 10--- First", "2026-12-31 T 30--- Last",
        "2027-01-01 T 21--- Middle")


def check_conflict(root):
    name = root / "live.agd"
    name.write_bytes(native("1984-02-29 N ----- Old"))
    replacement = native("1984-02-29 N ----- New")
    out = run(root, "nEdited\nswKEEP.AGD\nq", "LIVE.AGD",
              after_load=lambda: name.write_bytes(replacement))
    assert b"File changed on disk" in out
    assert contents(name) == replacement
    assert contents(root / "keep.agd") == native("1984-02-29 N ----- Old",
                                                "1984-02-29 N ----- Edited")
    (root / "log.txt").write_bytes(b"untouched")
    for keys in ("eLOG.TXT\nq", "wKEEP.AGD\nq"):
        assert b"File already exists" in run(root, keys, "LIVE.AGD")
    assert (root / "log.txt").read_bytes() == b"untouched"


def check_bad_files(root):
    original = native("2026-12-31 N ----- Still here")
    (root / "live.agd").write_bytes(original)
    bad = [b"AGENDA 1\r\n", native("2023-02-29 N ----- Bad date"),
           native("1984-01-01 A 24:10 Bad time"), native("1984-01-01 T 12--- Bad status"),
           native("1984-01-01 T 40--- Bad priority"), native("1984-01-01 N ----- " + "x"*61),
           native() + b"More\r\n", native("1984-01-01 N ----- Bad\x1btext"),
           native(*(["1984-01-01 N ----- Overflow"] * 201))]
    for data in bad:
        (root / "bad.agd").write_bytes(data)
        out = run(root, "oBAD.AGD\neCHECK.TXT\nq", "LIVE.AGD")
        assert b"Invalid, incomplete" in out
        assert b"Still here" in contents(root / "check.txt")
        (root / "check.txt").unlink()


def check_capacity(root):
    records = ["2000-02-29 N ----- " + str(i).zfill(3) + "x"*57 for i in range(200)]
    original = native(*records)
    (root / "full.agd").write_bytes(original + b"\0" * (-len(original) % 128))
    out = run(root, "nExtra\ndxyzseFULL.TXT\nq", "FULL.AGD")
    assert b"Agenda full" in out and b"Undone" in out
    assert contents(root / "full.agd") == original
    lines = contents(root / "full.txt").splitlines()
    assert len(lines) == 202 and lines[-1] == b"Note    199" + b"x"*57


def check_highlight(root):
    # Only the selected date is reversed, in its Monday-first cell. Cross a
    # week, a month and the day view, with an entry on some of the dates.
    from datetime import date, timedelta
    (root / "mark.agd").write_bytes(native("2027-01-03 N ----- One", "2027-01-31 N ----- Two"))
    day, moves = date(2027, 1, 1), {"j": 7, "k": -7}
    keys = ["j", "j", "k", "j", "j", "j", "k", "k", "k"]
    out = run(root, "/2027-01-01\n" + "".join(keys) + "dmq", "MARK.AGD")
    frames = [s for s in screens(out) if s.text[23] == "Ready"][1:]
    expected = [day]
    for key in keys:
        expected.append(expected[-1] + timedelta(days=moves[key]))
    assert len(frames) == len(expected) + 2, len(frames)
    for frame, day in zip(frames[:-2] + frames[-1:], expected + expected[-1:]):
        cell = day.day - 1 + day.replace(day=1).weekday()
        row, column = 4 + cell // 7, 2 + 5 * (cell % 7)
        mark = "*" if (day.month, day.day) in ((1, 3), (1, 31)) else " "
        assert frame.text[row][column:column + 3] == f"{day.day:2d}{mark}", (day, frame.text[row])
        marked = [(r, c) for r in range(4, 10) for c in range(80) if frame.colors[r][c] == "G"]
        assert marked == [(row, column + i) for i in range(3)], (day, marked)
    assert not any("G" in colors for colors in frames[-2].colors)


if __name__ == "__main__":
    for check in (check_round_trip, check_dates, check_edits, check_tasks,
                  check_conflict, check_bad_files, check_capacity, check_highlight):
        with tempfile.TemporaryDirectory() as folder:
            check(Path(folder))
        print("PASS", check.__name__, flush=True)
