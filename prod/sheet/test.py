"""Exercise the shipped CMD in a disposable CP/M drive."""

from pathlib import Path
import re
import fcntl
import os
import pty
import subprocess
import select
import shutil
import sys
import time
import termios
import tty
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from vt52 import screens

cmd = Path(__file__).resolve().with_name("sheet.cmd")
GRID_ORIGIN = b"\x1bY  "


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


READY = b"Ready\x1b[em]"


def run(folder, commands, *args, after_load=None, until_saved=False, steps=()):
    for overlay in ("shsylk.ovr", "shedit.ovr", "shutil.ovr"):
        shutil.copyfile(cmd.with_name(overlay), folder / overlay)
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
                if until_saved:
                    return output + read_until(proc, b"\x1bY6 \x1bKSaved\x1bY7 \x1bK" + READY)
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


def ready_screens(output):
    return [screen for screen in screens(output) if screen.text[23] == "Ready"]


def check_layout(folder):
    out = run(folder, "/goto A20\n/goto A22\n/goto AZ255\n/help\n/quit\n")
    frames = ready_screens(out)
    expected = [
        (1, 1, "A"),
        (1, 20, "A"),
        (3, 22, "A"),
        (236, 255, "AZ"),
        (236, 255, "AZ"),
    ]
    assert len(frames) == len(expected), len(frames)
    for frame, (first, active, col) in zip(frames, expected):
        assert col in frame.text[0].split() and frame.colors[0] == "B" * 80, frame.text[0]
        for offset in range(20):
            colors = ["B"] * 4 + ["@"] * 76
            if first + offset == active:
                index = 4 + 11 * (5 if col == "AZ" else 0)
                colors[index : index + 11] = "G" * 11
            assert frame.text[1 + offset] == f"{first + offset:3d}", (first, offset)
            assert frame.colors[1 + offset] == "".join(colors), (first, offset)
        assert frame.text[21] == f"{col}{active}"
        assert frame.text[22].startswith("Arrows move")
    formula = "=" + "1+" * 34 + "10"
    out = run(folder, f"/goto AZ255\n{formula}\n/quit!\n")
    assert b"\x1bY5 \x1bKAZ255  " + formula.encode() in out
    assert len("Edit: " + formula) < 80


def check_vertical_scroll(root):
    # Moving down exposes row 21. Return to the top of the scrolling
    # area, then move up to bring its original first row back into view.
    def at(y, x=0):
        return b"\x1bY" + bytes([32 + y, 32 + x])

    for frozen in (0, 2):
        setup = "/goto B3\n/freeze\n" if frozen else ""
        first = frozen + 1
        out = run(root, setup + f"/goto A20\n/down\n/goto A{first + 1}\n/up\n/quit!\n")
        down, _, up = out.split(b"Ready")[-4:-1]
        for frame, drop, insert, old, number in (
            (down, first, 20, 19, 21), (up, 20, first, first + 1, first)
        ):
            shift = at(drop) + b"\x1bM" + at(insert) + b"\x1bL"
            clear = at(old, 4) + b" " * 11
            heading = at(insert) + b"\x1bb@\x1bcB" + f"{number:3d} ".encode() + b"\x1bbG\x1bc@"
            cursor = b"\x1bb@\x1bcG" + b" " * 11 + b"\x1bbG\x1bc@"
            assert shift + clear + heading + b"\x1bK" + cursor + at(21) in frame, frame
            assert GRID_ORIGIN not in frame and frame.count(b"\x1bcB") == 1
            assert at(21) + b"\x1bK" + f"A{number}  ".encode() in frame

    # Whole-line operations would disturb the other pane or leave stale
    # range attributes on retained rows.
    for setup in ("/split v\n/goto A20\n", "/goto A20\n/range\n"):
        out = run(root, setup + "/down\n/quit!\n")
        assert b"\x1bM" not in out and b"\x1bL" not in out
        assert out.count(GRID_ORIGIN) >= 2 and b"A21  " in out


def check_views(root):
    # Freeze row 1 and column A, then jump to the opposite corner.
    out = run(root, "/width 15\n/goto B2\n/freeze\n/goto AZ255\n/quit!\n")
    frame = out.rsplit(GRID_ORIGIN, 1)[1]
    header = frame.split(b"\x1bY", 1)[0].split(b"\x1bcB", 1)[1]
    assert header.split() == [b"A", b"AV", b"AW", b"AX", b"AY", b"AZ"]
    assert header.index(b"A") == 11
    assert b"\x1bcB  1 " in frame and b"\x1bcB255 " in frame

    # An independent second pane stays at A1. Linked movement preserves
    # the pane offset. Both modes keep the active address on line 22.
    for mode, keys, address, pane_origin, cursor in [
        ("h", "/goto AZ255\n/pane\n", "A1", (42, 32), (43, 36)),
        ("v", "/sync on\n/goto F6\n/pane\n", "F6", (32, 72), (38, 98)),
    ]:
        out = run(root, f"/split {mode}\n{keys}/quit\n")
        assert b"\x1bY" + bytes(pane_origin) + b"\x1bb@\x1bcB" in out
        frame = out.split(b"Ready")[-2]
        assert GRID_ORIGIN not in frame
        assert b"\x1bY" + bytes(cursor) + b"\x1bb@\x1bcG" in frame
        assert b"\x1bY5 \x1bK" + address.encode() + b"  " in frame
    out = run(root, "/view\ns" + "v\n/width all 20\n/goto C1\n/freeze\n/quit!\n")
    assert b"Split (h/v/off)" in out and b"Choose fewer title rows or columns" in out


def check_selection_paint(root):
    # Ctrl-B anchors at A1, End extends to F1, and Copy releases the range.
    # Inspect the terminal writes as well as the status. A final screenshot
    # alone cannot tell whether an otherwise correct highlight flickered.
    out = run(root, "\x02\x1a\x03/quit\n")
    assert out.count(b"\x1bE") == 1
    # CP/M and Concurrent consoles use different visibility commands. Every
    # input wait must finish before the next screen write, including in menus.
    hide = re.search(rb"\x1b[fn](?=\x1bE)", out).group()
    show = b"\x1bm" if hide == b"\x1bn" else b"\x1be"
    waits = out.split(show)
    assert waits[0].endswith(b"Ready") and waits[-1].strip() == b""
    assert all(chunk.startswith(hide) and chunk.count(hide) == 1 for chunk in waits[1:-1])
    navigation = out.split(b"Ready", 1)[1]
    assert b"Range A1:A1" in navigation and b"Range A1:F1" in navigation
    assert b"Copied" in navigation
    selecting = navigation.split(b"Copied", 1)[0]
    assert b"Arrows move" not in selecting and b"Ready" not in selecting
    # Every grid write is on row 1: six changed cells on extension, then the
    # five former range cells on release. The cursor on F1 stays white.
    positions = re.findall(rb"\x1bY([!-4])(.)", navigation)
    starts = [(b"!", bytes([32 + 4 + 11 * c])) for c in range(6)]
    assert positions == starts + starts[:-1], positions


def check_pane_focus(root):
    # Scroll the wide D column into the space vacated by A. Neither linking
    # nor switching focus should recompute that width or redraw either grid.
    out = run(root, "/split v\n/goto D1\n/width 30\n/goto A1\n/goto C1\n"
              "/right\n/sync on\n/pane\n/pane\n/quit!\n")
    sync, to_right, to_left = out.split(b"Ready")[-4:-1]
    writes = rb"\x1bY([ -4])(.)"
    assert not re.findall(writes, sync), sync
    # D1 starts after the row header and B/C. A1 in the right pane starts at 44.
    for frame, active in ((to_right, 44), (to_left, 26)):
        assert re.findall(writes, frame) == [(b"!", bytes([32 + x])) for x in (26, 44)]
        assert b"\x1bY!" + bytes([32 + active]) + b"\x1bb@\x1bcG" in frame


def check_wide_column_scroll(root):
    # G would displace five neighbours if the viewport insisted on showing
    # its complete width. Crossing each edge should displace just one.
    out = run(root, "/goto G1\n/width 60\n/goto A1\n/goto F1\n/right\n/right\n/quit!\n")
    for frame, names in zip(out.split(GRID_ORIGIN)[-2:], ("BCDEFG", "CDEFGH")):
        heading = frame.split(b"\x1bcB", 1)[1].split(b"\x1bY", 1)[0]
        assert len(heading) == 80 and heading.split() == [c.encode() for c in names]
    out = run(root, "/width all 19\n/quit!\n")
    heading = out.rsplit(GRID_ORIGIN, 1)[1].split(b"\x1bcB", 1)[1].split(b"\x1bY", 1)[0]
    assert len(heading) == 80 and heading.split() == [b"A", b"B", b"C", b"D"]
    # Five 15-character columns leave one spare position, too little for "...".
    out = run(root, "/width all 15\n/quit!\n")
    heading = out.rsplit(GRID_ORIGIN, 1)[1].split(b"\x1bcB", 1)[1].split(b"\x1bY", 1)[0]
    assert len(heading) == 80 and heading.split() == [b"A", b"B", b"C", b"D", b"E"]


def check_horizontal_cache(root):
    # B1 remains visible when G enters the grid. An edit to A1 changes
    # its result, and changing the format changes only the displayed text.
    out = run(root, "2\n/goto B1\n=A1*5\n/goto G1\n/goto A1\n3\n/goto G1\n"
              "/goto B1\n/format fixed 2\n/goto A1\n/goto G1\n/quit!\n")
    right = [frame.text[1][4:15].strip() for frame in ready_screens(out) if frame.text[21] == "G1"]
    assert right == ["10.00000", "15.00000", "15.00"], right

    # A and G, and rows 1 and 21, share cache slots. Show all four
    # simultaneously with frozen titles, then return to the original view.
    out = run(root, "Alpha\n/goto G1\nGolf\n/goto A21\nApril\n/goto G21\nGamma\n"
              "/goto B2\n/freeze\n/goto G21\n/goto B2\n/quit!\n")
    away, back = ready_screens(out)[-2:]
    assert away.text[1].split() == ["1", "Alpha", "Golf"]
    assert away.text[20].split() == ["21", "April", "Gamma"]
    assert back.text[1].split() == ["1", "Alpha"]


def check_entry_repaint(root):
    # B2 and D2 are constants, C1 and C3 depend on A1 and E1 does not. A
    # committed entry must update every result that depends on it in each pane
    # without sending other cells.
    setup = ("2\n/goto B2\nName\n/goto D2\n9\n/goto C1\n=A1*5\n/goto C3\n=C1+SUM(A1:B2)\n"
             "/goto E1\n=D2*2\n/goto A1\n")
    entries = [("3\n", "3", "15.00000", "18.00000"), ("Text\n", "Text", "0", "0"),
               ("\x7f", "", "0", "0"), ("=D2-1\n", "8.000000", "40.00000", "48.00000")]
    for split, tops in (("", (0,)), ("/split h\n", (0, 10))):
        out = run(root, setup + split + "".join(e[0] for e in entries) + "/quit!\n")
        frames = ready_screens(out)[-len(entries):]
        for frame, (_, a1, c1, c3) in zip(frames, entries):
            for top in tops:
                row = [frame.text[top + 1 + i].ljust(80) for i in range(3)]
                cells = [row[0][4:15], row[0][26:37], row[2][26:37], row[1][15:26], row[1][37:48]]
                numbers = [value.strip() for value in cells]
                assert numbers[3] == "Name" and float(numbers[4]) == 9, numbers
                for shown, wanted in zip(numbers, (a1, c1, c3)):
                    if wanted[:1].isdigit():
                        assert float(shown) == float(wanted), (numbers, a1, c1, c3)
                    else:
                        assert shown == wanted, (numbers, a1, c1, c3)
        # Grid writes after the last commit: the two results, then the entry.
        last = re.split(rb"Edit: ", out)[-1]
        writes = [(y[0] - 32, x[0] - 32) for y, x in re.findall(rb"\x1bY(.)(.)", last) if y[0] < 53]
        assert writes == [(top + r, c) for top in tops for r, c in ((1, 26), (3, 26), (1, 4))], writes


def check_dependents(root):
    """Every way of naming A1 must follow it, in either evaluation order."""
    setup = "".join(f"/goto {cell}\n{entry}\n" for cell, entry in (
        ("A2", "10"), ("A3", "20"), ("E1", "1"), ("E2", "5"),
        ("B1", "=B2+1"), ("B2", "=B3+1"), ("B3", "=$A$1"),
        ("C1", "=SUM(A1:A3)"), ("C2", "=MAX(A1...A3)"), ("C3", "=SUM(a1 ~ A3,1)"),
        # The lookup result is in A1, four columns left of its key.
        ("D1", "=@lookup(1,E1:E2,-4)"), ("D2", "=IF(A1>5,1,0)"), ("D3", "=CHOOSE(1,A1:A2)"),
        # A standing cycle must not hide an error that is still on its way.
        ("F2", "=F2"), ("F1", "=F2+B1")))
    cycle, error = ["#CYCLE"] * 9, ["#ERROR"] * 9
    # Results of B1:B3, C1:C3 and D1:D3 for each entry in A1. F1 is always a
    # cycle, except that an error takes precedence.
    entries = [("7\n", [9, 8, 7, 37, 20, 38, 7, 1, 7]), ("=B1\n", cycle),
               ("4\n", [6, 5, 4, 34, 20, 35, 4, 0, 4]), ("=1/0\n", error),
               ("\x7f", [2, 1, 0, 30, 20, 31, 0, 0, 0]), ("=E2*2\n", [12, 11, 10, 40, 20, 41, 10, 1, 10])]
    out = run(root, setup + "/goto A1\n" + "".join(e[0] for e in entries) + "/quit!\n")
    for frame, (entry, wanted) in zip(ready_screens(out)[-len(entries):], entries):
        shown = [frame.text[1 + row][4 + 11 * col:15 + 11 * col].strip()
                 for col in (1, 2, 3) for row in range(3)]
        assert [v if v[:1] == "#" else float(v) for v in shown] == wanted, (entry, shown)
        assert frame.text[1][59:70].strip() == ("#ERROR" if wanted == error else "#CYCLE"), entry


def check_saved_view(root):
    # A layout-only edit is worth saving, even on an empty worksheet.
    out = run(root, "/width 15\n/goto B2\n/freeze\n/load OLD.SLK\n/save VIEW.SLK\n/quit\n")
    assert b"Save first, or quit and discard changes" in out
    (root / "old.slk").write_bytes(cmd.with_name("budget.slk").read_bytes())
    (root / "broken.slk").write_bytes(b"ID;PSHEET\r\nF;W1 52 75\r\nBAD\r\n")

    # Read the rendered grid at AZ255. Only a restored freeze leaves A and
    # row 1 in view. Its header position also measures the restored width.
    for path, commands in [
        ("VIEW.SLK", ""),
        ("OLD.SLK", "/load VIEW.SLK\n"),
        ("VIEW.SLK", "/load BROKEN.SLK\n"),
    ]:
        out = run(root, commands + "/goto AZ255\n/quit\n", path)
        if "BROKEN" in commands:
            assert b"Invalid or unsupported" in out
        frame = out.rsplit(GRID_ORIGIN, 1)[1]
        heading = frame.split(b"\x1bcB", 1)[1].split(b"\x1bY", 1)[0]
        assert heading.index(b"A") == 11 and heading.split()[-1] == b"AZ"
        assert b"\x1bcB  1 " in frame and b"\x1bcB255 " in frame

    out = run(root, "/load OLD.SLK\n/goto AZ255\n/quit\n", "VIEW.SLK")
    frame = out.rsplit(GRID_ORIGIN, 1)[1]
    assert b"\x1bcB236 " in frame and b"     AU         AV" in frame


def check_load_origin(root):
    # Compare the first grid after /load with a cold open of the same file.
    (root / "view.slk").write_bytes(
        b"ID;PSHEET;ZFREEZE 1 1\r\nC;Y1;X2;K\"Amount\"\r\nE\r\n"
    )
    cold = run(root, "/quit\n", "VIEW.SLK")
    loaded = run(root, "/goto AZ255\n/load VIEW.SLK\n/quit\n")

    def grid(output):
        return output.rsplit(GRID_ORIGIN, 1)[1].split(b"\x1bY5 ", 1)[0]

    assert b"Amount" in grid(cold)
    assert grid(loaded) == grid(cold)

    # In a split session both panes belong to the newly opened worksheet.
    out = run(root, "/split v\n/goto AZ255\n/pane\n/goto AY254\n/sync on\n"
                    "/load VIEW.SLK\n/pane\n/quit\n")
    frame = out.rsplit(GRID_ORIGIN, 1)[1]
    assert frame.count(b"Amount") == 2 and b"\x1bY5 \x1bKA1  " in frame


def check_format_coordinates(root):
    # X and Y carry independently across cell and format records. A width
    # record must leave both untouched, including for relative formulas.
    (root / "format.slk").write_bytes(
        b"ID;PTEST\r\nP;PGeneral\r\nC;Y1;X1;K10\r\nF;Y2;X2;P0\r\nC;K20\r\n"
        b"F;Y3;P0\r\nF;W4 5 15\r\nC;ERC[1]+1\r\nF;X3;P0\r\nC;K30\r\nE\r\n"
    )
    out = run(root, "/save COPY.SLK\n/quit\n", "FORMAT.SLK")
    assert final_cell(out, 1, 0) == b"10.00000"
    assert final_cell(out, 2, 1) == b"20.00000"
    assert final_cell(out, 3, 1) == b"31.00000"
    assert final_cell(out, 3, 2) == b"30.00000"
    records = (root / "copy.slk").read_bytes().splitlines()
    assert b"C;Y3;X2;ERC[1]+1" in records
    # An out-of-bounds inherited address must trigger rollback.
    (root / "badpos.slk").write_bytes(b"ID;PTEST\r\nF;X53;Y1;P0\r\nC;K99\r\nE\r\n")
    out = run(root, "/load BADPOS.SLK\n/quit\n", "COPY.SLK")
    assert b"Invalid or unsupported" in out and final_cell(out, 2, 1) == b"20.00000"


def check_wide_references(root):
    # The menu accepts all five characters. Invalid destinations leave the
    # cursor on AZ255, so the subsequent edit must land there too.
    out = run(root, "/\naz255\n/goto BA1\n/goto AA256\n/goto A1x\n/right\n"
              "11\n/goto Z1\n5\n/goto AA1\n7\n/goto Z2\n=$Z1+Z$1\n"
              "\x02/goto AA2\n/fillright\n/goto A1\n=SUM(Z2:AA2)+$AZ$255\n"
              "/save WIDE.SLK\n/quit!\n")
    assert out.count(b"Use /goto A1 through AZ255") == 3
    assert b"Range Z2:AA2" in out and b"AA2  =$Z1+AA$1" in out
    records = (root / "wide.slk").read_bytes().splitlines()
    assert b"C;Y255;X52;K11" in records and b"C;Y2;X27;ER[-1]C26+R1C" in records
    out = run(root, "/goto AA2\n/goto Z2\n\x02/goto AA2\n/print EDGE.PRN\n/quit\n", "WIDE.SLK")
    assert b"AA2  =$Z1+AA$1" in out
    assert report_pages(root / "edge.prn") == [[b"   10.00000   12.00000"]]
    assert float(final_cell(run(root, "/quit\n", "WIDE.SLK"), 1, 0)) == 33

    # Changing the number of column letters must preserve padded row digits.
    out = run(root, "=Z009\n\x03/right\n\x16\x03/left\n\x16/goto AZ255\n=1+\n"
              "/save BAD.SLK\n/quit!\n")
    assert b"B1  =AA009" in out and b"A1  =Z009" in out
    assert b"Cannot save formula in AZ255" in out


def check_wide_edits(root):
    # Insert, delete and move across the boundary with an external dependent.
    out = run(root, "/goto Z1\n3\n/format fixed 2\n/goto AA1\n4\n"
              "/goto A1\n=$Z$1+AA1\n/goto Z1\n/inscol\n/goto A1\n"
              "/goto Z1\n/delcol\n/goto A1\n/goto Z1\n\x02/goto AA1\n"
              "/move AA1\n/goto A1\n/save MOVED.SLK\n/quit\n")
    # Check the formula after each edit, independent of status-line redraws.
    formulas = re.findall(rb"\x1bY5 \x1bKA1  =([^\x1b]+)", out)
    assert formulas[:4] == [b"$Z$1+AA1", b"$AA$1+AB1", b"$Z$1+AA1", b"$AA$1+AB1"]
    records = (root / "moved.slk").read_bytes().splitlines()
    assert b"F;Y1;X27;FF2G" in records and b"C;Y1;X28;K4" in records
    assert float(final_cell(run(root, "/quit\n", "MOVED.SLK"), 1, 0)) == 7

    # One extra column letter would overflow the cell, even with row padding.
    expr = "Z" + "0" * 68 + "1"
    out = run(root, f"={expr}\n/save PRE.SLK\n/inscol\n/save POST.SLK\n/quit!\n")
    assert b"Insert would exceed a formula limit" in out
    assert (root / "pre.slk").read_bytes() == (root / "post.slk").read_bytes()


def check_large_count(root):
    # This 70-character formula counts 4,160 entries eight times. A signed
    # 16-bit accumulator wraps to -32,256 on the last range.
    records = [f"C;Y{r};X{c};K1" for r in range(1, 81) for c in range(1, 53)]
    data = "\r\n".join(["ID;PSHEET2", *records, "E", ""])
    (root / "many.slk").write_bytes(data.encode())
    expr = "COUNT(" + ",".join(["A1:AZ80"] * 8) + ")"
    run(root, f"/goto A81\n={expr}\n/format fixed 0\n/print TOTAL.PRN\n/quit!\n", "MANY.SLK")
    assert report_pages(root / "total.prn") == [[b"      33280"]]


def check_wide_load(root):
    # The clipboard and staged formats must coexist through a load and a
    # rollback. At 14 and 15 rows a permanent display cache broke the load.
    (root / "target.slk").write_bytes(b"ID;PSHEET2\r\nF;C52;FF2G\r\nC;Y255;X52;K9\r\nE\r\n")
    (root / "bad.slk").write_bytes(b"ID;PSHEET2\r\nF;C52;FF4G\r\nC;Y255;X53;K8\r\nE\r\n")
    for rows in (10, 14, 15):
        records = [f"C;Y{r};X{c};K{100*r+c}" for r in range(1, rows + 1) for c in range(1, 53)]
        data = "\r\n".join(["ID;PSHEET2", *records, "E", ""])
        (root / "source.slk").write_bytes(data.encode())
        out = run(root, f"\x02/goto AZ{rows}\n\x03/load TARGET.SLK\n/load BAD.SLK\n"
                  "\x16/save RESULT.SLK\n/quit!\n", "SOURCE.SLK")
        for marker in (b"Copied", b"Loaded", b"Invalid or unsupported", b"Pasted", b"Saved"):
            assert marker in out, (rows, marker, out[-400:])
        expected = ["ID;PSHEET2", "F;C52;FF2G", *records, "C;Y255;X52;K9", "E"]
        saved = (root / "result.slk").read_bytes().split(b"\x1a", 1)[0].decode().splitlines()
        assert saved == expected, rows
        (root / "result.slk").unlink()

    # Long labels exhaust the clipboard. A failed cut must preserve the
    # source and previous copy, and leave enough stack to load and save.
    label = "x" * 70
    labels = [f'C;Y{r};X{c};K"{label}"' for r in range(1, 11) for c in range(1, 53)]
    original = ("ID;PSHEET2\r\n" + "\r\n".join(labels) + "\r\nE\r\n").encode()
    (root / "long.slk").write_bytes(original)
    out = run(root, "\x03\x02/goto AZ10\n\x18/save INTACT.SLK\n/load TARGET.SLK\n"
              "\x16/save AGAIN.SLK\n/quit!\n", "LONG.SLK")
    assert b"Clipboard memory full" in out and b"Loaded" in out and b"Pasted" in out
    assert (root / "intact.slk").read_bytes().split(b"\x1a", 1)[0] == original
    saved = (root / "again.slk").read_bytes().splitlines()
    assert labels[0].encode() in saved and b"C;Y255;X52;K9" in saved


def check_reference_modes(root):
    # Four distinct inputs expose a row or column moving under the wrong mode.
    out = run(root, "2\n/goto B1\n3\n/goto A2\n5\n/goto B2\n7\n"
              "/goto C3\n=$A$1+A$1+$A1+A1\n\x03/goto D4\n\x16/save MIX.SLK\n/quit\n")
    assert final_cell(out, 3, 2) == b"8.000000" and final_cell(out, 4, 3) == b"17.00000"
    records = (root / "mix.slk").read_bytes().splitlines()
    expr = b"R1C1+R1C[-2]+R[-2]C1+R[-2]C[-2]"
    assert b"C;Y3;X3;E" + expr in records and b"C;Y4;X4;E" + expr in records

    # Reopen, copy up and left onto a cleared cell, then insert through all
    # four targets. Structural edits move fixed coordinates as well.
    out = run(root, "/goto C3\n\x08/goto D4\n\x03/goto C3\n\x16/goto A1\n/insrow\n/inscol\n"
              "/save INSERT.SLK\n/quit\n", "MIX.SLK")
    records = (root / "insert.slk").read_bytes().splitlines()
    expr = b"R2C2+R2C[-2]+R[-2]C2+R[-2]C[-2]"
    assert b"C;Y4;X4;E" + expr in records and b"C;Y5;X5;E" + expr in records
    out = run(root, "/quit\n", "INSERT.SLK")
    assert final_cell(out, 4, 3) == b"8.000000" and final_cell(out, 5, 4) == b"17.00000"

    # Insertion budgets packed sizes assuming padded row numbers keep their
    # width. Copy uses the same spelling when crossing a decimal boundary.
    out = run(root, "/goto B1\n=$A009\n\x03/goto B2\n\x16/quit!\n")
    assert b"B2  =$A010" in out

    # An external producer uses standard R1C1. Copying its fixed range
    # endpoint down-right must keep B1 fixed and move the relative endpoint.
    (root / "extern.slk").write_bytes(
        b"ID;PTEST\r\nC;Y1;X2;K3\r\nC;Y2;X2;K7\r\nC;Y3;X3;ESUM(R1C2:R[-1]C[-1])\r\nE\r\n")
    out = run(root, "/goto C3\n\x03/goto D4\n\x16/save EXCOPY.SLK\n/quit\n", "EXTERN.SLK")
    assert b"C;Y4;X4;ESUM(R1C2:R[-1]C[-1])" in (root / "excopy.slk").read_bytes()
    # The expanded range now includes the original C3 formula.
    assert final_cell(out, 4, 3) == b"20.00000"


def check_fill(root):
    # Mark from the bottom right and leave a label on the clipboard. The
    # source row includes a label, a number, a mixed formula and a blank.
    out = run(root, "'Item\n\x03/goto B1\n5\n/goto C1\n=$B1+B$1\n/goto D4\n99\n"
              "\x02/goto A1\n/filldown\n/save DOWN.SLK\n"
              "/goto C4\n\x02/goto E1\n/fillright\n/goto F5\n\x16/save RIGHT.SLK\n/quit\n")
    down = (root / "down.slk").read_bytes().splitlines()
    right = (root / "right.slk").read_bytes().splitlines()
    for row in range(1, 5):
        prefix = f"C;Y{row};X".encode()
        assert prefix + b'1;K"Item"' in down and prefix + b"2;K5" in down
        assert prefix + b"3;ERC2+R1C[-1]" in down
        assert not any(line.startswith(prefix + b"4;") for line in down)
        for col in (3, 4, 5):
            assert prefix + f"{col};ERC2+R1C[-1]".encode() in right
    assert b'C;Y5;X6;K"Item"' in right
    assert final_cell(out, 4, 4) == b"20.00000"

    # Translation fails only at the last destination. Saving the sheet again
    # must reproduce its original bytes, including already-visited cells.
    out = run(root, "1\n/goto A2\n=AY1\n/goto B1\n7\n/save BEFORE.SLK\n"
              "/goto A1\n\x02/goto C2\n/fillright\n/save AFTER.SLK\n/quit\n")
    assert b"Formula exceeds fill limits" in out
    assert (root / "after.slk").read_bytes() == (root / "before.slk").read_bytes()

    # Each source label is legal, but replicating the row exceeds EXTRA.
    label = "x" * 70
    out = run(root, f"'{label}\n/goto B1\n'{label}\n/goto C1\n'{label}\n/goto D1\n'{label}\n"
              "/save SMALL.SLK\n/goto A1\n\x02/goto D255\n/filldown\n/save STILL.SLK\n/quit\n")
    assert b"Worksheet full" in out
    assert (root / "small.slk").read_bytes() == (root / "still.slk").read_bytes()


def check_number_formats(root):
    # A twelve-month budget uses the same rate in every formula. Format the
    # empty total row first to check that filling it preserves its presentation.
    run(root, "0.075\n/format col percent 2\n/goto B2\n100\n"
        "\x02/goto M2\n/fillright\n/goto B3\n\x02/goto M3\n/format fixed 2\n"
        "/goto B3\n=B2*(1+$A$1)\n\x02/goto M3\n/fillright\n/save BUDGET12.SLK\n/quit\n")
    records = (root / "budget12.slk").read_bytes().splitlines()
    assert b"F;C1;F%2G" in records and b"C;Y1;X1;K0.075" in records
    for col in range(2, 14):
        assert f"F;Y3;X{col};FF2G".encode() in records
        assert f"C;Y3;X{col};ER[-1]C*(1+R1C1)".encode() in records
    out = run(root, "0.10\n/goto B4\n=SUM(B3:M3)\n/format fixed 2\n"
              "/goto B5\n=AND(COUNT(B3:M3)=12,MIN(B3:M3)=MAX(B3:M3))\n/quit!\n",
              "BUDGET12.SLK")
    assert final_cell(out, 1, 0) == b"10.00%" and final_cell(out, 3, 1) == b"110.00"
    assert final_cell(out, 4, 1) == b"1320.00" and float(final_cell(out, 5, 1)) == 1

    # Decimal rounding, explicit General over a column default, leap dates,
    # blank-cell styling, and a date that will not fit its column.
    out = run(root, "0.125\n/format col fixed 0\n/goto A2\n0.25\n/format general\n"
              "/goto B1\n=MDY(2,29,2024)\n/format date\n/goto C1\n/format date\n"
              "0\n/width 5\n/save STYLES.SLK\n/quit\n")
    assert final_cell(out, 1, 0) == b"0" and final_cell(out, 1, 1) == b"2024-02-29"
    assert b"####" in out
    out = run(root, "/goto C1\n/width 11\n/insrow\n/inscol\n/quit!\n", "STYLES.SLK")
    assert final_cell(out, 2, 3) == b"1979-01-01"
    assert final_cell(out, 3, 0) == b"0.2500000" and final_cell(out, 2, 1) == b"2024-02-29"

    # Discard staged formats if a later SYLK record is invalid. The active
    # sheet has only formatted blanks, so the no-cell load path matters too.
    (root / "badfmt.slk").write_bytes(b"ID;PTEST\r\nF;C1;FF5G\r\nBAD\r\n")
    out = run(root, "/format col percent 0\n/save BLANK.SLK\n/load BADFMT.SLK\n"
              "0.001\n/save KEEP.SLK\n/quit\n")
    assert b"Invalid or unsupported" in out and final_cell(out, 1, 0) == b"0%"
    assert b"F;C1;F%0G" in (root / "keep.slk").read_bytes().splitlines()


def check_structural_delete(root):
    # Deleting an endpoint contracts the range. A scalar or a whole range
    # on the erased row remains distinguishable from a reference to a blank.
    out = run(root, "10\n/goto A2\n20\n/goto A3\n30\n"
              "/goto B3\n=$A$1+A3\n/goto C3\n=SUM(A1:A3)\n"
              "/goto D3\n=AVERAGE(A1:B1)\n/goto E3\n=IF(0,A1,9)\n"
              "/goto F3\n=ISERROR(B3)\n/goto A1\n/delrow\n/save DEL.SLK\n/quit\n")
    for frame in (out, run(root, "/quit\n", "DEL.SLK")):
        assert final_cell(frame, 2, 1) == final_cell(frame, 2, 3) == b"#REF!"
        assert [float(final_cell(frame, 2, c)) for c in (0, 2, 4, 5)] == [30, 50, 9, 1]
    # Remove the middle of a range and check that fixed and relative targets
    # to its right, including column defaults, both shift left.
    out = run(root, "2\n/goto B1\n3\n/goto C1\n5\n/format col fixed 2\n"
              "/goto E1\n=$C$1+SUM(A1:C1)\n/goto B1\n/delcol\n/save COL.SLK\n/quit\n")
    assert final_cell(out, 1, 1) == b"5.00" and float(final_cell(out, 1, 3)) == 12
    assert b"F;C2;FF2G" in (root / "col.slk").read_bytes().splitlines()


def check_structural_move(root):
    # Overlap down/right, including a blank that must erase its destination.
    # D1 depends on the entire moved block and B2 depends on another source.
    out = run(root, "2\n/format col fixed 2\n/goto B1\n3\n/goto B2\n=$A$1+B1\n"
              "/goto B3\n99\n/goto D1\n=SUM(A1:B2)\n/goto A1\n\x03"
              "\x02/goto B2\n/move B2\n/goto E1\n\x16/save MOVE.SLK\n/quit\n")
    assert b"Moved" in out
    for frame in (out, run(root, "/quit\n", "MOVE.SLK")):
        assert final_cell(frame, 1, 0) == final_cell(frame, 3, 1) == b""
        assert final_cell(frame, 2, 1) == b"2.00"
        assert [float(final_cell(frame, r, c)) for r, c in ((2, 2), (3, 2), (1, 3), (1, 4))] == [3, 5, 10, 2]
    # Reverse the overlapping move. Both endpoints and the dependent formula
    # must return to their source coordinates without a second translation.
    out = run(root, "/goto B2\n\x02/goto C3\n/move A1\n/save BACK.SLK\n/quit\n", "MOVE.SLK")
    assert final_cell(out, 1, 0) == b"2.00" and float(final_cell(out, 1, 3)) == 10
    assert float(final_cell(out, 2, 1)) == 5 and final_cell(out, 3, 2) == b""

    # Partial intersection, out-of-bounds destination, and expansion past
    # TEXTLEN must each fail before overwriting values or formats.
    out = run(root, "/goto A1\n/move D2\n\x02/goto B2\n/move AZ255\n"
              "/save SAME.SLK\n/quit\n", "BACK.SLK")
    assert b"Move crosses a referenced range" in out and b"Move exceeds worksheet" in out
    assert (root / "same.slk").read_bytes() == (root / "back.slk").read_bytes()
    formula = "A1" + "+1" * 34
    out = run(root, f"10\n/goto B3\n={formula}\n/save FULL.SLK\n"
              "/goto A1\n/delrow\n/move A100\n/save NOEDIT.SLK\n/quit\n")
    assert out.count(b"Edited formula too long") == 2
    assert (root / "full.slk").read_bytes() == (root / "noedit.slk").read_bytes()


def report_pages(path):
    """Read CP/M logical text, independent of trailing record padding."""
    data = path.read_bytes().split(b"\x1a", 1)[0]
    pages = []
    for page in data.split(b"\f"):
        assert page.endswith(b"\r\n"), page
        lines = page[:-2].split(b"\r\n")
        assert len(lines) <= 60 and all(len(line) <= 80 for line in lines)
        pages.append(lines)
    return pages


def check_budget_report(root):
    # The rate occupies the top-left title cell. Freeze at B2 so each
    # horizontal page repeats it and the expense labels beneath it.
    months = "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()
    entries = ["0.075", "/format percent 2", "/goto A2", "'Net", "/goto A3", "'Total"]
    for i, month in enumerate(months):
        col = chr(ord("B") + i)
        entries += [f"/goto {col}1", "'" + month, f"/goto {col}2", str(100 + i * 10)]
    entries += ["/goto B2", "/freeze", "\x02/goto M3", "/format fixed 2",
                "/goto B3", "=B2*(1+$A$1)", "\x02/goto M3", "/fillright",
                "/save ANNUAL.SLK", "/quit"]
    run(root, "\n".join(entries) + "\n")
    # Change the rate after reopening. Export the unsaved recalculation and
    # verify that neither the export nor its selection marks the edits saved.
    out = run(root, "0.10\n/goto M3\n\x02/goto A1\n/print ANNUAL.PRN\n"
              "/load ANNUAL.SLK\n/goto B3\n/quit!\n", "ANNUAL.SLK")
    assert b"Report written" in out and b"Save first" in out
    assert final_cell(out, 1, 0) == b"10.00%" and final_cell(out, 3, 1) == b"110.00"
    expected = []
    for start in (0, 6):
        group = months[start:start + 6]
        heading = "     10.00%" + "".join(f" {m:<10}" for m in group)
        net = [100 + 10 * i for i in range(start, start + 6)]
        expected.append([heading.rstrip().encode(),
                         (" Net       " + "".join(f"{n:11.2f}" for n in net)).encode(),
                         (" Total     " + "".join(f"{n * 1.1:11.2f}" for n in net)).encode()])
    assert report_pages(root / "annual.prn") == expected


def check_report_pagination(root):
    # Two horizontal bands and two vertical pages, including an exact
    # 80-column fit. Only headings that intersect the selection may repeat.
    (root / "pages.slk").write_bytes(
        b'ID;PSHEET2;ZFREEZE 1 1\r\nF;W1 4 20\r\nF;W5 5 20\r\n'
        b'C;Y1;X1;K"Title"\r\nC;Y1;X4;K4\r\nC;Y1;X5;K5\r\n'
        b'C;Y60;X1;K"Sixty"\r\nC;Y61;X1;K"Last"\r\nC;Y61;X5;K61\r\nE\r\n')
    out = run(root, "\x02/goto E61\n/print BOTH.PRN\n/print AGAIN.PRN\n"
              "\x02/goto D1\n\x02/goto E1\n/print HEAD.PRN\n/quit\n", "PAGES.SLK")
    assert b"Report written" in out
    pages = report_pages(root / "both.prn")
    assert [len(p) for p in pages] == [60, 60, 2, 2]
    assert len(pages[0][0]) == 80 and pages[0][0].endswith(b"4.000000")
    assert pages[1][0].startswith(b" Title") and pages[1][0].endswith(b"5.000000")
    assert pages[0][-1] == pages[1][-1] == b" Sixty"
    assert pages[2] == [pages[0][0], b" Last"]
    assert pages[3] == [pages[1][0], b" Last" + b" " * 27 + b"61.00000"]
    assert report_pages(root / "again.prn") == pages
    assert report_pages(root / "head.prn") == [[b" " * 12 + b"4.000000" + b" " * 12 + b"5.000000"]]

    # The first horizontal page fits but the next column cannot fit beside
    # the frozen title. The prior report must survive the failed export.
    (root / "wide.slk").write_bytes(
        b"ID;PSHEET2;ZFREEZE 0 1\r\nF;W1 1 20\r\nF;W3 3 65\r\nE\r\n")
    out = run(root, "\x02/goto C1\n/print BOTH.PRN\n/print *.PRN\n"
              "/print TOOLONG99.PRN\n/quit\n", "WIDE.SLK")
    assert b"Frozen columns leave too little room" in out and out.count(b"Use /print FILE.PRN") == 2
    assert report_pages(root / "both.prn") == pages and not list(root.glob("*.tmp"))
    (root / "open.prn").write_bytes(b"ID;PSHEET2\r\nE\r\n")
    out = run(root, "/print OPEN.PRN\n/quit\n", "OPEN.PRN")
    assert b"different from the worksheet" in out
    assert (root / "open.prn").read_bytes() == b"ID;PSHEET2\r\nE\r\n"


def check_mixed_range_limits(root):
    # The first copies fit. The final destination would put the relative
    # endpoint beyond the fixed one, so even earlier destinations stay intact.
    out = run(root, "/goto B2\n=SUM(A1:$B$1)\n/goto D2\n99\n/save BEFORE.SLK\n"
              "/goto B2\n\x03/goto D2\n\x16/goto B2\n\x02/goto D2\n/fillright\n"
              "/save AFTER.SLK\n/quit\n")
    assert b"Formula exceeds paste limits" in out and b"Formula exceeds fill limits" in out
    before = (root / "before.slk").read_bytes()
    assert before == (root / "after.slk").read_bytes()
    assert b"\n" not in before.split(b"\x1a", 1)[0].replace(b"\r\n", b"")

    # A two-dimensional range works for SUM, but is a value error for NPV.
    # Both translations must remain editable and survive a save and reload.
    out = run(root, "10\n/goto B2\n=NPV(0,$A1:A3)\n\x03/goto C2\n\x16"
              "/goto B4\n=SUM($A1:A1)\n\x03/goto C4\n\x16/save SERIES.SLK\n/quit!\n")
    for frame in (out, run(root, "/quit\n", "SERIES.SLK")):
        assert final_cell(frame, 2, 2) == b"#ERROR" and float(final_cell(frame, 4, 2)) == 10


def check_csv_open(root):
    # No Ctrl-Z or final newline. The final CP/M record has zero padding.
    original = (b'\xef\xbb\xbf"Description, size";ID;Price;Note\r\n'
                b'"Nut, ""large""";001;2.5;"42"\n'
                b'Bolt;;-1.2e3;=A1')
    source = root / "sales.csv"
    source.write_bytes(original)
    out = run(root, "/save SALES.CSV\n/save\n/quit!\n", "SALES.CSV")
    assert b"Use /save FILE.SLK" in out and source.read_bytes() == original
    native = (root / "sales.slk").read_bytes()
    assert native.startswith(b"ID;PSHEET2")
    for record in (b'C;Y1;X1;K"Description, size"', b'C;Y2;X1;K"Nut, ""large"""',
                   b'C;Y2;X2;K"001"', b'C;Y2;X3;K2.5', b'C;Y2;X4;K"42"',
                   b'C;Y3;X3;K-1.2e3', b'C;Y3;X4;K"=A1"'):
        assert record in native, native
    assert b"C;Y3;X2;" not in native

    # A partial byte-order mark belongs to the first field in an 8-bit file.
    (root / "local.csv").write_bytes(b"\xef\xbbX,2\r\n")
    out = run(root, "/load LOCAL.CSV\n/export LOCAL.TSV\n/quit!\n")
    assert b"Loaded" in out
    assert (root / "local.tsv").read_bytes().rstrip(b"\x1a") == b'"\xef\xbbX"\t2\r\n'

    # An existing native file must survive both default and explicit Save.
    out = run(root, "/load sales.csv\n99\n/save\n/save SALES.SLK\n"
              "/save COPY.SLK\n88\n/save\n/quit!\n")
    assert out.count(b"save under another name") == 2, out[-500:]
    assert (root / "sales.slk").read_bytes() == native and source.read_bytes() == original
    assert b"C;Y1;X1;K88" in (root / "copy.slk").read_bytes()

    (root / "tabs.tsv").write_bytes(b'First, last\t"X\tY"\r\nA;B\t3\x1agarbage')
    out = run(root, "/load TABS.TSV\n/save\n/export COPY.TSV\n/quit!\n")
    assert (root / "copy.tsv").read_bytes().rstrip(b"\x1a") == (
        b'"First, last"\t"X\tY"\r\n"A;B"\t3\r\n')
    assert (root / "tabs.slk").read_bytes().startswith(b"ID;PSHEET2")
    (root / "mix.csv").write_bytes(b"First, last;Price\n")
    run(root, "/load MIX.CSV SEMICOLON\n/export MIX.TSV\n/quit\n")
    assert (root / "mix.tsv").read_bytes().rstrip(b"\x1a") == b'"First, last"\t"Price"\r\n'


def check_csv_export(root):
    # Export must preserve the dirty flag, active file and reversed selection.
    out = run(root, "10\n/save WORK.SLK\n/goto B2\n=A1+2\n/format fixed 2\n"
              "/goto C2\n'Q,\"x\"\n/export ALL.CSV\n\x02/goto B2\n"
              "/export PART.TSV formulas\n/export VIEW.CSV formatted semicolon\n"
              "/export WORK.SLK\n/quit\n/save\n/quit!\n")
    assert b"Save first or use /quit!" in out and b"Use /export FILE.CSV" in out
    rows = (root / "all.csv").read_bytes().rstrip(b"\x1a").splitlines()
    assert rows[0] == b"10,," and rows[1].endswith(b',"Q,""x"""')
    assert float(rows[1].split(b",")[1]) == 12
    assert (root / "part.tsv").read_bytes().rstrip(b"\x1a") == b'"=A1+2"\t"Q,""x"""\r\n'
    assert (root / "view.csv").read_bytes().rstrip(b"\x1a") == b'12.00;"Q,""x"""\r\n'
    assert b"C;Y2;X2;ER[-1]C[-1]+2" in (root / "work.slk").read_bytes()
    assert not list(root.glob("*.tmp"))


def check_csv_limits(root):
    # A full-width row of escaped quotes exceeds 7 KiB on disk.
    row = b",".join([b'"' * 142] * 52) + b"\r\n"
    (root / "wide.csv").write_bytes(b"\n" * 254 + row)
    run(root, "/export WIDE.TSV\n/quit\n", "WIDE.CSV")
    result = (root / "wide.tsv").read_bytes().rstrip(b"\x1a")
    assert result == (b"\t" * 51 + b"\r\n") * 254 + row.replace(b",", b"\t")

    # Fail after some data has already been inserted. The saved worksheet
    # must still contain the prior formula, cached result and custom style.
    prior = b"ID;PSHEET2\r\nF;Y1;X1;FF2G\r\nC;Y1;X1;E1+2\r\nE\r\n"
    (root / "prior.slk").write_bytes(prior)
    cases = [(b'"open', b"Invalid CSV field"), (b'"end"x', b"Invalid CSV field"),
             (b'a"b', b"Invalid CSV field"), (b"a\x00b", b"Invalid CSV field"),
             (b'"a\nb"', b"Invalid CSV field"), (b"x" * 71, b"CSV field too long"),
             (b"," * 52, b"Too many columns"), (b"\n" * 255, b"Too many rows"),
             (row * 18, b"Worksheet full")]
    for data, error in cases:
        (root / "bad.csv").write_bytes(b"4,5\n" + data)
        out = run(root, "/load BAD.CSV\n/save\n/quit!\n", "PRIOR.SLK")
        assert error in out and final_cell(out, 1, 0) == b"3.00", (error, out[-400:])
        assert (root / "prior.slk").read_bytes().rstrip(b"\x1a") == prior
        assert not (root / "bad.slk").exists() and not list(root.glob("*.tmp"))


def check_overlays(root):
    # Paste, format and save use all three overlays. The original clipboard
    # and the saved file's version must still belong to the resident program.
    out = run(root, "19\n\x03/right\n\x16/format fixed 2\n/save SWAP.SLK\n"
              "/right\n\x16/save\n/quit\n")
    saved = (root / "swap.slk").read_bytes()
    assert out.count(b"Saved") == 2 and b"C;Y1;X3;K19" in saved
    assert b"F;Y1;X2;FF2G" in saved

    # A missing overlay must leave the session usable, including unsaved edits.
    out = run(root, "19\n/save SHSYLK.OVR\n/print TEST.PRN\n/save OK.SLK\n/quit\n",
              after_load=lambda: (root / "shutil.ovr").unlink())
    assert b"Use /save FILE.SLK" in out and b"Cannot open shutil.ovr" in out
    assert b"C;Y1;X1;K19" in (root / "ok.slk").read_bytes()

    # The Aztec loader terminates the program on a damaged overlay. Leave
    # a real header in the truncated case to exercise the payload check.
    header = cmd.with_name("shutil.ovr").read_bytes()[:128]
    for damaged in (b"", b"bad header" * 20, header):
        out = run(root, "27\n/print LOST.PRN\n/save SAFE.SLK\n/quit!\n",
                  after_load=lambda: (root / "shutil.ovr").write_bytes(damaged))
        assert b"Cannot open shutil.ovr" in out and b"Saved" in out, out[-160:]
        assert b"C;Y1;X1;K27" in (root / "safe.slk").read_bytes()
        assert not (root / "lost.prn").exists()


def check_file_identity(root):
    old = b"ID;PSHEET2\r\nC;Y1;X1;K19\r\nE\r\n"
    original = root / "forecast.slk"
    original.write_bytes(old)
    out = run(root, "42\n/save FORECAST2.SLK\n/save FORECAST.SLK2\n/save *.SLK\n/quit!\n")
    assert out.count(b"Use /save FILE.SLK") == 3 and original.read_bytes() == old
    # The current program and its overlays must survive a mistaken Save As.
    program = root / "sheet.cmd"
    program.write_bytes(b"program")
    out = run(root, "19\n/save 0/Sheet.Cmd\n/save COPY.SLK\n/quit!\n")
    assert b"Use /save FILE.SLK" in out and program.read_bytes() == b"program"
    assert b"C;Y1;X1;K19" in (root / "copy.slk").read_bytes()

    # An omitted user area and the explicit current user name the same file.
    current = root / "current.prn"
    current.write_bytes(old)
    out = run(root, "/print CURRENT.PRN\n/quit\n", "0/CURRENT.PRN")
    assert b"different from the worksheet" in out and current.read_bytes() == old

    # A different spelling of the active file must also honor the save stamp.
    changed = old.replace(b"K19", b"K20")
    out = run(root, "21\n/save 0/FORECAST.SLK\n/quit!\n", "FORECAST.SLK",
              after_load=lambda: original.write_bytes(changed))
    assert b"File changed on disk" in out and original.read_bytes() == changed


def check_operations(root):
    for name in ("budget", "weekly"):
        source = cmd.with_name(name + ".slk")
        (root / source.name).write_bytes(source.read_bytes())
    out = run(root, "/range\n\x02/quit\n")
    assert b"Range A1:A1" in out and out.count(b"Ready") == 2
    # Copy a formula down, then insert through its source range on both axes.
    out = run(
        root,
        "/goto B6\n\x03/down\n\x16/insrow\n/inscol\n" "/save SHIFT.SLK\n/quit\n",
        "WEEKLY.SLK",
    )
    assert b"Copied" in out and b"Pasted" in out
    saved = (root / "shift.slk").read_bytes()
    assert b"C;Y6;X3;EAVERAGE(R[-4]C:R[-2]C)" in saved
    assert b"C;Y8;X3;EAVERAGE(R[-5]C:R[-3]C)" in saved
    out = run(root, "/quit\n", "SHIFT.SLK")
    assert final_cell(out, 6, 2) == b"12.00000"
    assert final_cell(out, 8, 2) == b"14.00000"
    out = run(
        root,
        "/goto C1\n=@IF(GT(B2,40),ROUND(12.345,2),1/0)\n" "/save CALC.SLK\n/quit\n",
        "BUDGET.SLK",
    )
    assert final_cell(out, 1, 2) == b"12.35000"
    assert final_cell(run(root, "/quit\n", "CALC.SLK"), 1, 2) == b"12.35000"
    out = run(
        root,
        "/goto C1\n=LOOKUP(2,A2:A4)\n/goto C2\n=NPV(0,B2:B4)\n"
        "/save SERIES.SLK\n/quit\n",
        "WEEKLY.SLK",
    )
    assert b"#ERROR" not in out
    out = run(root, "/quit\n", "SERIES.SLK")
    assert final_cell(out, 2, 2) == b"36.00000"
    assert final_cell(out, 1, 2) == b"12.00000"
    out = run(root, "/goto AZ255\n1\n/insrow\n/inscol\n/quit!\n")
    assert out.count(b"Insert would discard an occupied cell") == 2


def final_cell(output, row, col):
    """Read a field of the grid shown when the program last waited for a key."""
    line = screens(output)[-1].text[row]
    return line[4 + 11 * col : 4 + 11 * (col + 1)].strip().encode("latin1")


def check_formula_baseline(root):
    # The inputs occupy F1:F4. F3 contains a label and F4 is blank.
    # This file uses SYLK addresses. Opening, editing, saving and reopening
    # exercise both formula translators and the evaluator in the shipped CMD.
    cases = [
        ("SUM(R1C6:R4C6)", 8),
        ("AVERAGE(R1C6:R4C6)", 4),
        ("MIN(R1C6:R4C6)", 2),
        ("MAX(R1C6:R4C6)", 6),
        ("COUNT(R1C6:R4C6)", 2),
        ("ABS(-4)", 4),
        ("SQRT(9)", 3),
        ("SQR(-3)", 9),
        ("SIN(0)", 0),
        ("COS(0)", 1),
        ("ATAN(0)", 0),
        ("EXP(0)", 1),
        ("LN(1)", 0),
        ("LOG(1000)", 3),
        ("FACT(5)", 120),
        ("INT(2.9)", 2),
        ("NOT(0)", 1),
        ("TAN(0)", 0),
        ("ASIN(0)", 0),
        ("ACOS(1)", 0),
        ("EQ(2,2)", 1),
        ("GT(4,5)", 0),
        ("LT(4,5)", 1),
        ("AND(1,0)", 0),
        ("OR(0,1)", 1),
        ("MOD(-7,3)", 2),
        ("ROUND(123,-1)", 120),
        ("IF(0,1/0,8)", 8),
        ("LOOKUP(4,R6C5:R7C5)", 11),
        ("NPV(1,R1C6:R2C6)", 2.5),
        ("2+3*4", 14),
        ("(2+3)*4", 20),
        ("2^3^2", 512),
        ("-2^2", -4),
        ("AVG(1,3)", 2),
        ("ARCTAN(0)", 0),
        ("2+3>4", 1),
        ("1>=2", 0),
        ("2<3", 1),
        ("2<=2", 1),
        ("2<>3", 1),
        ("2=3", 0),
        ("AND(TRUE(),1,1)", 1),
        ("OR(FALSE(),0,1)", 1),
        ("LOG10(100)", 2),
        ("ROUND(PI())", 3),
        ("ISNA(NA())", 1),
        ("ISERROR(ERROR())", 1),
        ("ISERROR(1/0)", 1),
        ("LOOKUP(4,R6C5:R7C5,0)", 3),
        ("ISNA(LOOKUP(2,R6C5:R7C5))", 1),
        ("ROUND(FV(.1,2,-10,-100),1)", 142),
        ("PV(0,2,-10,-100)", 120),
        ("PMT(0,2,100,NA())", -50),
        ("PERIODS(0,-10,100,0)", 10),
        ("ROUND(RATE(2,0,-100,121),2)", 0.1),
        ("ROUND(IRR(-10,R6C6:R6C6),2)", 0.1),
        ("MDY(1,1,1979)", 0),
        ("YEAR(-1)", 1978),
        ("MONTH(VMDY(2,29,2000))", 2),
        ("DAY(MDY(2,29,1900))", 1),
        ("ISERROR(VMDY(2,29,1900))", 1),
        ("HMS(11,60)", 0.5),
        ("HOUR(-.25)", 18),
        ("MINUTE(HMS(11,5,19))", 5),
        ("SECOND(HMS(11,5,19))", 19),
        ("COUNT(SUM(R1C6:R2C6))", 1),
        ("DOTPROD(R6C5:R7C5,R6C6:R7C6)", 118),
        ("CHOOSE(2,R6C6:R7C6)", 17),
        ("VALUE(R3C6)", 0),
        ("ISERROR(DOTPROD(R6C5:R7C5,R6C6:R6C6))", 1),
        ("ISNA(CHOOSE(0,3,7))", 1),
        ("CHOOSE(2,1/0,8)", 8),
        ("ROUND(RATE(2,0,-100,81),2)", -0.1),
        ("ISERROR(IRR(3,R6C6:R7C6))", 1),
    ]
    records = [
        "ID;PSHEET",
        "C;Y1;X6;K2",
        "C;Y2;X6;K6",
        'C;Y3;X6;K"units"',
        "C;Y6;X5;K3",
        "C;Y7;X5;K5",
        "C;Y6;X6;K11",
        "C;Y7;X6;K17",
    ]
    for index, (expr, _) in enumerate(cases):
        row, col = divmod(index, 4)
        records.append(f"C;Y{row + 1};X{col + 1};E{expr}")
    (root / "formulas.slk").write_bytes(("\r\n".join(records + ["E", ""])).encode())

    # F1 changes from 2 to 4, affecting range operations and discounted flows.
    updated = {
        "SUM(R1C6:R4C6)": 10,
        "AVERAGE(R1C6:R4C6)": 5,
        "MIN(R1C6:R4C6)": 4,
        "NPV(1,R1C6:R2C6)": 3.5,
    }
    for commands, filename, changed in [
        ("/quit\n", "FORMULAS.SLK", False),
        ("/goto F1\n4\n/save RESULTS.SLK\n/quit\n", "FORMULAS.SLK", True),
        ("/quit\n", "RESULTS.SLK", True),
    ]:
        out = run(root, commands, filename)
        for index, (expr, expected) in enumerate(cases):
            row, col = divmod(index, 4)
            field = final_cell(out, row + 1, col)
            if changed:
                expected = updated.get(expr, expected)
            assert float(field) == expected, (filename, expr, field, expected)


def check_calculation_edges(root):
    # B1 and D1 straddle the formula they both read. Check the displayed
    # value in both locations, including after SYLK save and reload.
    cells = [
        ("NA()", b"#N/A"),
        ("ISNA(R1C3+R1C1)", 0),
        ("SQRT(-1)", b"#ERROR"),
        ("ISNA(R1C3+R1C1)", 0),
        ("RATE(2000,0,1,0)", b"#ERROR"),
        ("RATE(2000,0,0,-1)", b"#ERROR"),
        ("ISERROR(1E200*1E200)", 1),
        ("ISERROR((1E200*1E200)>0)", 1),
        ("IF(1,7,1E200*1E200)", 7),
        ("PV(1,2000,1,1)", -1),
        ("PMT(1,2000,1,1)", -1),
        ("PMT(-.5,2000,1,2)", -1),
        ("RATE(1,0,-100,101)", 0.01),
        ("RATE(10,-10,100,0)", 0),
        ("IRR(1,R1C26:R255C26)", b"#ERROR"),
        ("ISNA(SUM(R1C3,R1C1))", 0),
        ("ISERROR(R1C1+SQRT(-1))", 1),
        ("RATE(1,1,0,-1)", b"#ERROR"),
        ("ROUND(PV(1E-20,1E19,1,0)/1E19,6)", -0.951626),
        ("FV(1,2000,-1,1)", -1),
        ("PV(-.5,2000,.5,-1)", 1),
        ("PERIODS(1E-20,-10,100,0)", 10),
        ("RATE(1,0,-100,99)", -0.01),
        ("ISERROR((1E200*1E200)^0)", 1),
    ]
    records = ["ID;PSHEET"]
    for i, (expr, _) in enumerate(cells):
        row, col = divmod(i, 4)
        records.append(f"C;Y{row + 1};X{col + 1};E{expr}")
    (root / "edges.slk").write_bytes(("\r\n".join(records + ["E", ""])).encode())
    for name, out in [
        ("EDGES.SLK", run(root, "/save CHECK.SLK\n", "EDGES.SLK", until_saved=True)),
        ("CHECK.SLK", run(root, "/quit\n", "CHECK.SLK")),
    ]:
        failures = []
        for i, (expr, expected) in enumerate(cells):
            row, col = divmod(i, 4)
            field = final_cell(out, row + 1, col)
            if field.startswith(b"#") or isinstance(expected, bytes):
                actual = field
            else:
                actual = float(field)
            if actual != expected:
                failures.append((expr, actual, expected))
        assert not failures, (name, failures)


def check_comparisons(root):
    (root / "legacy.slk").write_bytes(
        b"ID;PSHEET\r\nC;Y1;X1;K5\r\nC;Y1;X2;K2\r\nC;Y1;X3;ESUM(R1C1:R1C2)\r\nE\r\n"
    )
    out = run(
        root,
        "/goto D1\n=A1>B1\n/goto E1\n=SUM(A1...B1)\n"
        "/goto D2\n=@LOG10(100)+A1\n\x03/down\n\x16/save NEW.SLK\n/quit\n",
        "LEGACY.SLK",
    )
    for frame in [out, run(root, "/quit\n", "NEW.SLK")]:
        assert [float(final_cell(frame, 1, c)) for c in (2, 3, 4)] == [7, 1, 7]
        assert float(final_cell(frame, 2, 3)) == 7
        assert float(final_cell(frame, 3, 3)) == 2


def check_review(root):
    out = run(
        root,
        "=MOD(10,B1)\n/goto B1\n=3\n/goto C1\n=MOD(10,B1)\n"
        "/goto D1\n=IF(1,7,)\n/goto E1\n=1.234567E30\n/quit!\n",
    )
    results = {
        "dependency order": final_cell(out, 1, 0)
        == final_cell(out, 1, 2)
        == b"1.000000",
        "IF argument syntax": final_cell(out, 1, 3) == b"#ERROR",
        "numeric field width": final_cell(out, 1, 4).lower().endswith(b"e+30"),
    }
    out = run(root, "=1 2\n/save SPACE.SLK\n/quit!\n")
    results["invalid formula save"] = (
        b"Cannot save formula in A1" in out and not (root / "space.slk").exists()
    )
    square = "+".join(["SQR(2)"] * 10)
    run(root, f"={square}\n/save SQUARE.SLK\n/quit!\n")
    results["long SQR round trip"] = (root / "square.slk").exists() and final_cell(
        run(root, "/quit\n", "SQUARE.SLK"), 1, 0
    ) == b"40.00000"
    assert all(results.values()), results


def check_conflict(root):
    path = root / "shared.slk"
    path.write_bytes(cmd.with_name("budget.slk").read_bytes())
    changed = path.read_bytes().replace(b"Food", b"Fuel")
    out = run(
        root,
        "/goto B2\n50\n/save\n/save MINE.SLK\n/quit\n",
        "SHARED.SLK",
        after_load=lambda: path.write_bytes(changed),
    )
    assert b"File changed on disk" in out
    assert path.read_bytes() == changed
    saved = run(root, "/save\n/save\n/quit!\n", "MINE.SLK")
    assert saved.count(b"Saved") == 2 and final_cell(saved, 2, 1) == b"50.00000"
    assert final_cell(saved, 5, 1) == b"85.00000"


def check_files(root):
    # A terminal interprets Escape followed immediately by a character as Alt.
    # Wait for Sheet to acknowledge cancellation before opening the menu.
    output = run(root, "/\nB2\n/save EDIT.SLK\n/quit\n",
                 steps=[("10\n", READY), ("\n5\x1b", READY)])
    # Esc cancels the tentative 105. Slash, Enter chooses Go to from the menu.
    assert b"Edit: 10" in output and b"Go to: " in output
    assert b"\x1bY5 \x1bKB2  " in output
    assert b"C;Y1;X1;K10\r\n" in (root / "edit.slk").read_bytes()
    (root / "bad.slk").write_bytes(b"ID;PTEST\r\nC;X1;Y1;K999\r\nBAD\r\n")
    output = run(
        root,
        '10\n/down\n2\n/goto B1\n=A1:A2\n/goto Z255\n\'Q;"A"\n/save TEST.SLK\n/quit\n',
    )
    saved = (root / "test.slk").read_bytes()
    assert b"SUM(RC[-1]:R[1]C[-1])" in saved and b'K"Q;;""A"""' in saved, saved
    output = run(root, "/load BAD.SLK\n/goto B1\n/save COPY.SLK\n/quit\n", "TEST.SLK")
    assert (
        b"Invalid or unsupported" in output and final_cell(output, 1, 1) == b"12.00000"
    ), output[-2000:]
    assert (root / "copy.slk").read_bytes() == saved
    output = run(root, "=B1\n/goto B1\n=A1\n/quit!\n")
    assert final_cell(output, 1, 0) == final_cell(output, 1, 1) == b"#CYCLE"


if __name__ == "__main__":
    checks = [
        check_review,
        check_calculation_edges,
        check_comparisons,
        check_formula_baseline,
        check_conflict,
        check_reference_modes,
        check_wide_references,
        check_wide_edits,
        check_wide_load,
        check_large_count,
        check_mixed_range_limits,
        check_csv_open,
        check_csv_export,
        check_csv_limits,
        check_overlays,
        check_file_identity,
        check_fill,
        check_number_formats,
        check_structural_delete,
        check_structural_move,
        check_budget_report,
        check_report_pagination,
        check_operations,
        check_layout,
        check_vertical_scroll,
        check_selection_paint,
        check_pane_focus,
        check_wide_column_scroll,
        check_horizontal_cache,
        check_entry_repaint,
        check_dependents,
        check_views,
        check_saved_view,
        check_load_origin,
        check_format_coordinates,
        check_files,
    ]
    for check in checks:
        with tempfile.TemporaryDirectory() as folder:
            check(Path(folder))
        print("PASS", check.__name__, flush=True)
