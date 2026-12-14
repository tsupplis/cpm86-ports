"""Drive the CP/M shell with its test-only stream driver on disposable files."""
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import time

PROGRAM = Path(__file__).with_name("dbtest.cmd").resolve()


def session(work, *lines):
    keys = ("\r".join(lines) + "\r").encode("ascii")
    run = subprocess.run(["emu2", PROGRAM], cwd=work, input=keys,
                         capture_output=True, timeout=15, check=True)
    # BDOS 1 echoes emu2's EOF byte if a script ends without QUIT.
    output = run.stdout.removesuffix(b"\xff\r\n")
    return output.decode("ascii").replace("\r", "").splitlines()


def records(path):
    data = path.read_bytes()
    count, start, width = struct.unpack_from("<IHH", data, 4)
    assert data[0] == 3 and data[start - 1] == 13
    end = start + count * width
    assert data[end] == 26
    return [data[i:i + width] for i in range(start, end, width)]


def command_lengths(work):
    # Straddle the Aztec console buffer boundary and fill DBUNK's line.
    # Check the stored bytes as well as synchronization after each CR.
    prefix = "replace value with "
    lines = ["create lengths", "value C 254", ""]
    expected = []
    for size in (126, 127, 128, 254, 255):
        value = str(size) + "x" * (size - len(prefix) - 4) + "Z"
        lines.extend(["append blank", prefix + value, "display"])
        expected.append(value)
    # A truncated prefix would still be a valid REPLACE. The next
    # DISPLAY must show the original value. Close stdin without QUIT.
    too_long = prefix + "y" * (256 - len(prefix))
    out = session(work, *lines, too_long, "display")
    rows = [f"#{i} VALUE={v}" for i, v in enumerate(expected, 1)]
    assert answers(out) == rows + ["? Input line too long", rows[-1]], out
    assert records(work / "lengths.dbf") == [
        b" " + v.encode("ascii").ljust(254) for v in expected
    ]


def create_and_edit(work):
    out = session(work, "create clients", "NAME C 12", "naMe N 4", "CITY C 8",
                  "DUE D", "FEE N 8 2", "PAID L", "", "append blank",
                  'replace name with "Ada Jones"', "replace city with Dublin",
                  "replace due with 20240229", "replace fee with +0007.2",
                  "replace paid with y", "append blank", "replace name with Kay",
                  "replace city with Dublin", "delete", "close", "quit")
    assert [s for s in out if s.startswith("?")] == ["? Duplicate field"], out
    assert records(work / "clients.dbf") == [
        b" Ada Jones   Dublin  20240229    7.20T",
        b"*Kay         Dublin                   "
    ]


def search_and_recall(work):
    create_and_edit(work)
    out = session(work, "use clients", "display structure", 'locate for CITY="Dublin"',
                  "list for fee = 7.20", "continue", "recall", "continue",
                  "skip -1", "display", "go top", "skip", "display", "quit")
    assert "2 records" in out and "FEE N 8 2" in out, out
    rows = [s.split(" NAME=")[0] for s in out if s.startswith("#")]
    assert rows == ["#1", "#1", "#2*", "#2", "#2"], out
    assert [s for s in out if s.startswith("?")] == ["? No match"], out
    assert records(work / "clients.dbf")[1].startswith(b" Kay")


def rejected_edits(work):
    create_and_edit(work)
    path = work / "clients.dbf"
    before = path.read_bytes()
    out = session(work, "use clients", "replace name with 'unterminated",
                  "replace city with Dublin junk", "replace city with Edinburgh",
                  "replace due with 20230229", "replace fee with 1234567",
                  "replace fee with 1.234", "replace paid with X", "delete all",
                  "go 99", "display", "close", "create clients", "X C 2", "",
                  "create other", "X C 2", "cancel", "quit")
    errors = [s for s in out if s.startswith("?")]
    assert len(errors) == 10, out
    assert any(s.startswith("#1 NAME=Ada Jones") for s in out), out
    assert path.read_bytes() == before and not (work / "other.dbf").exists()


def answers(out):
    return [s for s in out if s.startswith(("#", "?"))]


def seed(work, table, width, values):
    """Use a real DBUNK schema and write a known sequence of physical rows."""
    out = session(work, f"create {table}", f"NAME C {width}", "", "quit")
    assert not answers(out), out
    path = work / (table + ".dbf")
    data = bytearray(path.read_bytes())
    start = struct.unpack_from("<H", data, 8)[0]
    struct.pack_into("<I", data, 4, len(values))
    rows = b"".join(b" " + v.ljust(width, b" ") for v in values)
    path.write_bytes(data[:start] + rows + b"\x1a")


def seed_names(work):
    # xBaseJ generated this seven-page, two-level tree. Duplicates straddle
    # page boundaries and its NUL-padded keys reference space-padded DBF rows.
    values = [f"K{i * 29 % 60:03}".encode() for i in range(120)]
    seed(work, "names", 11, values)
    shutil.copyfile(Path(__file__).with_name("fixtures") / "names.ndx",
                    work / "names.ndx")
    return values


def imported_index(work):
    values = seed_names(work)
    queries = sorted(set(values))
    commands = ["seek " + k.decode() for k in queries]
    for index in ("set index to names", "index on name to rebuilt",
                  "set index to rebuilt"):
        out = session(work, "use names", index, *commands, "quit")
        assert answers(out) == [f"#{values.index(k)+1} NAME={k.decode()}"
                                for k in queries], out


def deep_index(work):
    # At width 100 a node holds only four keys. This forces internal splits
    # as well as root splits, with duplicate groups spanning multiple leaves.
    values = [f"K{i * 13 % 47:02}".encode() for i in range(240)]
    seed(work, "deep", 100, values)
    out = session(work, "use deep", "index on NAME to deep", "quit")
    assert not answers(out), out
    queries = sorted(set(values))
    out = session(work, "use deep", "set index to deep",
                  *["seek " + k.decode() for k in queries],
                  "seek absent", "display", "skip -1", "display", "quit")
    expected = [f"#{values.index(k)+1} NAME={k.decode()}" for k in queries]
    assert answers(out) == expected + ["? No match", "? Record out of range",
                                      f"#240 NAME={values[-1].decode()}"], out


def index_edits(work):
    out = session(work, "create edits", "name C 7", "qty N 3", "",
                  "index on name to ename", "seek blank", "append blank",
                  'seek ""', "replace name with Zed", "append blank",
                  "replace name with Ada", "append blank", "replace name with Ada",
                  "seek Ada", "delete", "seek Ada", "recall", "replace qty with 2",
                  "replace name with Ed", "seek Ada", "go top", "display",
                  "close", "use edits", "set index to ename", "seek Ed",
                  "replace name with Kit", "set index to", "seek Kit", "quit")
    assert answers(out) == [
        "? No match", "#1 NAME= QTY=", "#2 NAME=Ada QTY=", "#2* NAME=Ada QTY=",
        "#3 NAME=Ada QTY=", "#1 NAME=Zed QTY=", "#2 NAME=Ed QTY=  2",
        "? Set an index first"], out
    out = session(work, "use edits", "set index to ename", "seek Kit",
                  "index on qty to num", "seek 2", "quit")
    assert answers(out) == ["#2 NAME=Kit QTY=  2",
                            "#2 NAME=Kit QTY=  2"], out


def seed_edits(work):
    out = session(work, "create edits", "name C 7", "qty N 3", "",
                  "append blank", "replace name with Zed", "append blank",
                  "replace name with Kit", "replace qty with 2", "append blank",
                  "replace name with Ada", "index on name to ename", "quit")
    assert not answers(out), out


def index_recovery(work):
    seed_edits(work)
    path = work / "enames.ndx"
    path.write_bytes(b"unrelated file")
    dbf = (work / "edits.dbf").read_bytes()
    out = session(work, "use edits", "index on name to edits.dbf",
                  "index on name to enames", "quit")
    assert answers(out) == ["? Syntax error", "? Invalid or stale NDX"], out
    assert path.read_bytes() == b"unrelated file"
    assert (work / "edits.dbf").read_bytes() == dbf
    original = (work / "ename.ndx").read_bytes()
    for mutation in ("unfinished", "truncated", "wrong record", "wrong key"):
        data = bytearray(original)
        if mutation == "unfinished":
            data[:4] = bytes(4)
        elif mutation == "truncated":
            del data[-512:]
        elif mutation == "wrong record":
            struct.pack_into("<I", data, 520, 99)
        else:
            data[524] = ord("X")
        path.write_bytes(data)
        out = session(work, "use edits", "set index to ename", "set index to enames",
                      "seek Kit", "quit")
        why = ("? Incomplete index; rebuild with INDEX ON" if mutation == "unfinished"
               else "? Invalid or stale NDX")
        assert answers(out) == [why, "#2 NAME=Kit QTY=  2"], out
    path.write_bytes(bytes(4) + original[4:])
    out = session(work, "use edits", "index on name to enames", "close",
                  "use edits", "set index to enames", "seek Kit", "quit")
    assert answers(out) == ["#2 NAME=Kit QTY=  2"], out


def wait_root(path, ready):
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        if path.exists():
            data = path.read_bytes()
            if len(data) >= 1024 and bool(struct.unpack_from("<I", data)[0]) == ready:
                return
        time.sleep(0.01)
    raise AssertionError(f"index did not reach ready={ready}")


def interrupted_edit(work):
    # Start with a closed DBF. Observe the actual on-disk root transition
    # instead of guessing when emu2 has consumed its input.
    seed(work, "crash", 8, [b"old"])
    path = work / "crash.ndx"

    with subprocess.Popen(["emu2", PROGRAM], cwd=work, stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE) as guest:
        try:
            guest.stdin.write(b"use crash\rindex on name to crash\r")
            guest.stdin.flush()
            wait_root(path, True)
            guest.stdin.write(b"replace name with new\r")
            guest.stdin.flush()
            wait_root(path, False)
        finally:
            guest.kill()
            guest.wait(timeout=5)
    # A power loss can happen on either side of the DBF write. Rebuild must
    # find precisely the value which actually survived in the base table.
    value = records(work / "crash.dbf")[0][1:].rstrip().decode()
    assert value in ("old", "new")
    out = session(work, "use crash", "set index to crash", "index on name to crash",
                  "seek " + value, "quit")
    assert answers(out) == ["? Incomplete index; rebuild with INDEX ON",
                            "#1 NAME=" + value], out


def unavailable_index(work):
    # Withdraw the disposable file after creation, before the next command.
    # A failed invalidation must refuse both a replacement and an append.
    seed(work, "unavail", 8, [b"old"])
    path = work / "unavail.ndx"
    before = (work / "unavail.dbf").read_bytes()
    with subprocess.Popen(["emu2", PROGRAM], cwd=work, stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE) as guest:
        try:
            guest.stdin.write(b"use unavail\rindex on name to unavail\r")
            guest.stdin.flush()
            wait_root(path, True)
            path.rename(work / "saved.ndx")
            out, err = guest.communicate(b"replace name with new\rappend blank\rdisplay\rquit\r",
                                         timeout=5)
        finally:
            if guest.poll() is None:
                guest.kill()
                guest.wait(timeout=5)
    assert guest.returncode == 0, err
    failure = "? File I/O error (check name, access and disk space)"
    assert answers(out.decode().splitlines()) == [failure, failure, "#1 NAME=old"], out
    assert (work / "unavail.dbf").read_bytes() == before


def changed_index(work):
    # Simulate a disk swap or a damaged record pointer between commands.
    # Work on disposable files and wait for the real published header.
    for case in ("swapped", "pointer", "pending"):
        seed(work, case, 8, [b"Ada", b"Bob"])
        path = work / (case + ".ndx")
        with subprocess.Popen(["emu2", PROGRAM], cwd=work, stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE) as guest:
            try:
                guest.stdin.write(f"use {case}\rindex on name to {case}\r".encode())
                guest.stdin.flush()
                wait_root(path, True)
                if case == "pointer":
                    data = bytearray(path.read_bytes())
                    struct.pack_into("<I", data, 520, 2)
                    commands = b"seek Ada\rdisplay\rquit\r"
                else:
                    if case == "pending":
                        guest.stdin.write(b"replace name with Eve\r")
                        guest.stdin.flush()
                        wait_root(path, False)
                    data = b"other disk" + bytes(1014)
                    commands = (b"close\rquit\r" if case == "pending" else
                                b"replace name with Eve\rdisplay\rquit\r")
                path.write_bytes(data)
                out, err = guest.communicate(commands, timeout=5)
            finally:
                if guest.poll() is None:
                    guest.kill()
                    guest.wait(timeout=5)
        assert guest.returncode == 0, err
        expected = ["? Invalid or stale NDX"]
        if case != "pending":
            expected.append("#1 NAME=Ada")
        assert answers(out.decode().splitlines()) == expected, (case, out)
        assert path.read_bytes() == data
        assert records(work / (case + ".dbf")) == [
            b" Eve     " if case == "pending" else b" Ada     ", b" Bob     "]


def imported_fields(work):
    seed(work, "padded", 8, [b"Ada\0\0", b"A B"])
    out = session(work, "use padded", "index on name to padded", "seek Ada",
                  "locate for name=Ada", "quit")
    assert answers(out) == ["#1 NAME=Ada", "#1 NAME=Ada"], out
    seed(work, "embedded", 8, [b"A\0B", b"A B"])
    out = session(work, "use embedded", "locate for name=A",
                  "index on name to embedded", "close", "quit")
    assert answers(out) == ["? Invalid DBF layout"] * 3, out
    session(work, "create dup", "name c 8", "city c 8", "", "append blank", "quit")
    path = work / "dup.dbf"
    data = bytearray(path.read_bytes())
    data[64:68] = b"name"
    path.write_bytes(data)
    out = session(work, "use dup", "replace name with Eve", "quit")
    assert answers(out) == ["? Invalid DBF layout", "? Open a table first"], out
    assert path.read_bytes() == data


def cursor_bounds(work):
    seed_edits(work)
    out = session(work, "use edits", "continue", "go bottom", "skip",
                  "display", "go top", "skip -1", "display", "go 2147483648",
                  "display", "locate for name=missing", "continue", "skip -1",
                  "display", "close", "use edits", "continue", "quit")
    assert answers(out) == ["? Use LOCATE first", "? Record out of range",
                            "#3 NAME=Ada QTY=", "? Record out of range",
                            "#1 NAME=Zed QTY=", "? Record out of range",
                            "#1 NAME=Zed QTY=", "? No match", "? No match",
                            "#3 NAME=Ada QTY=", "? Use LOCATE first"], out


def schema_limits(work):
    bad_names = ["bad*", "abcdefghi", "a.", "q:a", "bad.1234", "bad..x"]
    bad_fields = ["bad C 255", "a N 21", "num N 3 2", "b D 4",
                  "1bad C 1", "f N -1", "g N 2 -1", "bad X", "bad C"]
    key = "a" * 100
    out = session(work, "help", *["create " + name for name in bad_names],
                  "create limits", *bad_fields, "x C 100", "y C 101", "",
                  "use edits", "append blank", "replace x with " + key,
                  "index on y to y", "index on x to x", "seek " + key,
                  "seek " + key + "x", "display", "quit")
    assert any(line.startswith("INDEX ON field") for line in out), out
    row = "#1 X=" + key + " Y="
    assert answers(out) == (["? Syntax error"] * len(bad_names) +
                            ["? Invalid field declaration"] * len(bad_fields) +
                            ["? Close the current table first",
                             "? Expected matching C (1-100 bytes), N or D field",
                             row, "? DBF limit exceeded", row]), out
    assert not (work / "y.ndx").exists()
    # A full 4,000-byte row includes its one-byte deletion marker.
    fields = [f"F{i} C 254" for i in range(15)] + ["tail C 189"]
    out = session(work, "create wide", *fields, "extra L", "", "append blank",
                  "replace tail with last", "close", "use wide", "display", "quit")
    assert answers(out)[0] == "? DBF limit exceeded" and len(answers(out)) == 2, out
    assert answers(out)[1].endswith(" TAIL=last"), out
    assert len(records(work / "wide.dbf")[0]) == 4000


def incompatible_files(work):
    # A rejected rebuild must preserve the destination, even if it is
    # a well-formed index belonging to another schema.
    seed_names(work)
    index = work / "names.ndx"
    before = index.read_bytes()
    seed(work, "short", 8, [b"Ada"])
    out = session(work, "use short", "set index to names", "index on name to names",
                  "replace missing with Ada", "index on missing to missing", "close",
                  "create other", "city C 11", "", "set index to names", "quit")
    mismatch = "? Expected matching C (1-100 bytes), N or D field"
    assert answers(out) == [mismatch, mismatch, "? Unknown field",
                            "? Unknown field", mismatch], out
    assert index.read_bytes() == before and not (work / "missing.ndx").exists()
    table = work / "short.dbf"
    data = bytearray(table.read_bytes())
    data[0] = 0x83  # dBASE III with memo fields
    table.write_bytes(data)
    out = session(work, "use short", "quit")
    assert answers(out) == ["? Unsupported DBF type"], out
    assert table.read_bytes() == data


def damaged_tree(work):
    # The independent fixture has multiple leaves. Corrupt the root, a
    # separator, the page count, or the child links one at a time.
    seed_names(work)
    original = (work / "names.ndx").read_bytes()
    root, pages = struct.unpack_from("<II", original)
    base = root * 512
    for offset, value in [(0, pages), (4, 0xffffffff), (base, 0xffffffff),
                          (base + 4, root), (base + 4, pages), (base + 12, 0),
                          (512, 0), (520, 0)]:
        data = bytearray(original)
        struct.pack_into("<I", data, offset, value)
        (work / "broken.ndx").write_bytes(data)
        out = session(work, "use names", "set index to broken", "seek K000", "quit")
        assert answers(out) == ["? Invalid or stale NDX", "? Set an index first"], out


def large_offsets(work):
    # Both files cross 64 KiB. Check the rightmost leaf and a duplicate
    # group spanning many leaves, then rebuild in reverse physical order.
    values = [f"{i:04}".encode() for i in range(720, 0, -1)] + [b"zz"] * 60
    seed(work, "large", 100, values)
    out = session(work, "use large", "index on name to large", "close",
                  "use large", "set index to large", "seek 0001", "seek 0720",
                  "seek zz", "replace name with aa", "seek zz", "quit")
    assert answers(out) == ["#720 NAME=0001", "#1 NAME=0720",
                            "#721 NAME=zz", "#722 NAME=zz"], out
    for ext in ("dbf", "ndx"):
        assert (work / ("large." + ext)).stat().st_size > 65536


def row_ids(out):
    return [s.split(" ", 1)[0] if s.startswith("#") else s for s in answers(out)]


def typed_indexes(work):
    from datetime import date

    rows = [("10.25", "20240229"), ("-3.50", "20000101"), ("0", "19991231"),
            ("0.10", "20240228"), ("10.25", "20240229"), ("", ""),
            ("-100", "00010101"), ("-0.01", "99991231")]
    commands = ["create typed", "fee N 12 2", "due D", "ok L", ""]
    for fee, due in rows:
        commands += ["append blank", f'replace fee with "{fee}"', f'replace due with "{due}"']
    out = session(work, *commands, "index on fee to fee", "seek +010.25",
                  'seek ""', "seek -0", "seek 0.1", "seek -3.50",
                  "index on due to due", "seek 20000101", "seek 20230229",
                  "display", "seek 20240229", 'seek ""', "quit")
    assert row_ids(out) == ["#1", "#6", "#3", "#4", "#2", "#2",
                            "? DBF limit exceeded", "#2", "#1", "#6"], out
    # Build independent one-leaf fixtures from calendar dates and Python's
    # binary64 conversion. Compare emitted slots, then attach our fixtures.
    for field in ("fee", "due"):
        entries = []
        for rec, (fee, due) in enumerate(rows, 1):
            value = float(fee or 0)
            if field == "due":
                value = date.fromisoformat(due).toordinal() + 1721425 if due else 0
            entries.append((value, rec))
        data = bytearray(1024)
        struct.pack_into("<IIIHHHH", data, 0, 1, 2, len(rows)+1, 8, 31, 1, 16)
        data[24:27] = field.upper().encode()
        struct.pack_into("<I", data, 512, len(rows))
        for i, (value, rec) in enumerate(sorted(entries)):
            struct.pack_into("<IId", data, 516 + 16*i, 0, rec, value)
        assert (work / (field + ".ndx")).read_bytes() == data
        (work / "external.ndx").write_bytes(data)
        out = session(work, "use typed", "set index to external", "set order to index",
                      "list", "index on ok to flags", "quit")
        assert row_ids(out) == [f"#{rec}" for _, rec in sorted(entries)] + [
            "? Expected matching C (1-100 bytes), N or D field"], out


def decimal_collisions(work):
    # All the first 70 values map to the same binary64 key. Exact lookup
    # must continue across leaf boundaries to distinguish the DBF literals.
    values = [str(10**19 + i) for i in range(70)] + ["99999999999999999999"]
    commands = ["create precise", "amount N 20", ""]
    for value in values:
        commands += ["append blank", "replace amount with " + value]
    out = session(work, *commands, "index on amount to amount", "close",
                  "use precise", "set index to amount", "set order to index",
                  "seek " + values[68], "skip -50", "display", "skip 52", "display",
                  "seek 10000000000000000085", "skip -1", "display", "quit")
    assert row_ids(out) == ["#69", "#19", "#71", "? No match", "#71"], out


def ordered_navigation(work):
    values = [f"K{i * 13 % 47:02}".encode() for i in range(240)]
    seed(work, "nav", 100, values)
    order = sorted(range(len(values)), key=values.__getitem__)
    ids = [f"#{i+1}" for i in order]
    out = session(work, "use nav", "set order to index", "index on name to nav",
                  "set order to index", "go bottom", "display", "skip -179", "display",
                  "skip 100", "display", "skip 200", "display", "go top", "display",
                  "skip -1", "display", "go 7", "list for name=K01", "display",
                  "list", "display", "set order to natural", "skip", "display",
                  "set order to index", "set index to", "go bottom", "display", "quit")
    matches = [f"#{i+1}" for i in order if values[i] == b"K01"]
    assert row_ids(out) == (["? Set an index first", ids[-1], ids[60], ids[160],
                             "? Record out of range", ids[160], ids[0],
                             "? Record out of range", ids[0]] + matches +
                            ["#7"] + ids + ["#7", "#8", "#240"]), out


def incremental_pages(work):
    # Moving the first key to a full rightmost leaf requires splits. A
    # fresh bulk build would shift nearly every entry in this sorted file.
    seed(work, "move", 100, [f"K{i:03}".encode() for i in range(120)])
    assert not answers(session(work, "use move", "index on name to move", "quit"))
    path = work / "move.ndx"
    before = path.read_bytes()
    out = session(work, "use move", "set index to move", "replace name with Z",
                  "close", "use move", "set index to move", "set order to index",
                  "go bottom", "display", "go top", "display", "quit")
    assert answers(out) == ["#1 NAME=Z", "#2 NAME=K001"], out
    after = path.read_bytes()
    changed = sum(before[i:i+512] != after[i:i+512] for i in range(0, len(before), 512))
    assert changed <= 7 and len(after) > len(before), (changed, len(after))

    # The first leaf now holds a single key. Removing that last key must
    # leave a valid tree, including after a close and a fresh validation.
    out = session(work, "use move", "set index to move", "go 2",
                  "replace name with Y", "close", "use move", "set index to move",
                  "set order to index", "go top", "display", "seek Y", "quit")
    assert answers(out) == ["#3 NAME=K002", "#2 NAME=Y"], out


def incremental_duplicates(work):
    # Existing rows must re-enter the middle of duplicate groups by
    # record number. Several changes to one row share the same old key.
    values = [str(i % 3) for i in range(90)]
    seed(work, "dups", 100, [v.encode() for v in values])
    commands = ["use dups", "index on name to dups"]
    for row in (1, 23, 45, 80, 90):
        commands += [f"go {row}", "replace name with temporary", "replace name with 1"]
        values[row-1] = "1"
    for value in ("1", "0", "2", "1"):
        commands += ["append blank", "replace name with " + value]
        values.append(value)
    out = session(work, *commands, "close", "use dups", "set index to dups",
                  "set order to index", "seek 1", "list", "quit")
    order = sorted(range(len(values)), key=values.__getitem__)
    assert row_ids(out) == ["#1"] + [f"#{i+1}" for i in order], out


def retry_partial_update(work):
    # Damage the destination leaf after validation. The move first removes
    # the source entry, then fails on the destination. A retry must recover
    # from the saved DBF, without attempting to remove that entry again.
    seed(work, "retry", 100, [f"K{i:03}".encode() for i in range(20)])
    path = work / "retry.ndx"
    with subprocess.Popen(["emu2", PROGRAM], cwd=work, stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE) as guest:
        try:
            guest.stdin.write(b"use retry\rindex on name to retry\r")
            guest.stdin.flush()
            wait_root(path, True)
            guest.stdin.write(b"replace name with Z\r")
            guest.stdin.flush()
            wait_root(path, False)
            data = bytearray(path.read_bytes())
            # Locate the leaf by its last physical record number.
            leaves = []
            for offset in range(512, len(data), 512):
                count, child = struct.unpack_from("<II", data, offset)
                if not child and struct.unpack_from("<I", data, offset+8+108*(count-1))[0] == 20:
                    leaves.append(offset)
            assert len(leaves) == 1
            struct.pack_into("<I", data, leaves[0], 0xffffffff)
            path.write_bytes(data)
            out, err = guest.communicate(b"seek Z\rseek Z\rquit\r", timeout=5)
        finally:
            if guest.poll() is None:
                guest.kill()
                guest.wait(timeout=5)
    assert guest.returncode == 0, err
    assert answers(out.decode().splitlines()) == ["? Invalid or stale NDX", "#1 NAME=Z"], out
    out = session(work, "use retry", "set index to retry", "seek K000", "seek Z", "quit")
    assert answers(out) == ["? No match", "#1 NAME=Z"], out


if __name__ == "__main__":
    for check in (command_lengths, create_and_edit, search_and_recall,
                  rejected_edits,
                  imported_index, deep_index, index_edits, index_recovery,
                  interrupted_edit, unavailable_index, cursor_bounds,
                  changed_index, imported_fields, schema_limits,
                  incompatible_files, damaged_tree, large_offsets,
                  typed_indexes, decimal_collisions, ordered_navigation,
                  incremental_pages, incremental_duplicates, retry_partial_update):
        with tempfile.TemporaryDirectory() as work:
            check(Path(work))
        print("PASS", check.__name__)
