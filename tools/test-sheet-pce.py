"""Exercise the actual Sheet keyboard and VGA output in a disposable CP/M-86 PCE guest."""

from pathlib import Path
import os
import pty
import select
import shutil
import subprocess
import sys
import tempfile
import time

root = Path(__file__).resolve().parents[1]
image = "cpm86-1.1.img"
with tempfile.TemporaryDirectory() as work:
    d = Path(work)
    shutil.copytree(root / "rom", d / "rom")
    shutil.copyfile(root / "ref" / image, d / "boot.img")
    cfg = (root / "cpm86.cfg").read_text().split("disk {")[0]
    (d / "demo.cfg").write_text(
        cfg.replace("sdl:lowpass=5000", "null")
        + 'disk { drive=0 type="auto" file="boot.img" }\ndisk { drive=1 type="auto" file="demo.img" }\n'
    )

    def run(*a):
        subprocess.run(a, cwd=root, check=True, timeout=30)

    run(
        sys.executable,
        "tools/pack_floppy_320.py",
        d / "logical.img",
        "--format",
        "cpm86-320",
        "--boot",
        "ref/bootsect.bin",
        "--loader",
        "ref/loader.bin",
    )
    run(
        "cpmcp",
        "-f",
        "cpm86-320",
        d / "logical.img",
        "prod/sheet/sheet.cmd",
        "prod/sheet/shsylk.ovr",
        "prod/sheet/shedit.ovr",
        "prod/sheet/shutil.ovr",
        "prod/sheet/budget.slk",
        "0:",
    )
    run(
        sys.executable,
        "tools/pack_floppy_order.py",
        "twist",
        d / "logical.img",
        d / "demo.img",
    )
    m, s = pty.openpty()
    proc = subprocess.Popen(
        ["pce-ibmpc", "-c", "demo.cfg", "-t", "null", "-g", "vga"],
        cwd=d,
        stdin=s,
        stdout=s,
        stderr=s,
    )

    def mon(cmd=None):
        if cmd:
            os.write(m, cmd.encode() + b"\n")
        out = b""
        end = time.monotonic() + 15
        while time.monotonic() < end:
            if select.select([m], [], [], 0.3)[0]:
                out += os.read(m, 65536)
                if out.endswith(b"\n-"):
                    return
        raise RuntimeError(cmd, out[-300:])

    def screen():
        mon("save scr.bin bin b800:0 fa0")
        data = (d / "scr.bin").read_bytes()
        return [
            data[160 * i : 160 * (i + 1) : 2].decode("cp437").rstrip()
            for i in range(25)
        ], data[1::2]

    def until(y, pattern, exact=False):
        for _ in range(30):
            mon("c 300000")
            lines, attr = screen()
            # screen() trims the VGA row. Restore its padding so an address
            # followed by two spaces matches a blank cell, but B2 cannot match B21.
            matches = lines[y] == pattern.rstrip() if exact else pattern in lines[y].ljust(80)
            if matches:
                return lines, attr
        raise AssertionError((y, pattern, lines))

    def key(k):
        mon("key " + k)
        mon("c 10000")

    def cursor_hidden():
        # BIOS data area 40:60 contains the end and start cursor scan lines.
        # Bit 5 of the start register disables the text cursor.
        mon("save cursor.bin bin 40:60 2")
        return bool((d / "cursor.bin").read_bytes()[1] & 0x20)

    def worksheet_command(text):
        key("slash")
        until(23, "Go to")
        for char in text:
            key({" ": "space", ".": "period"}.get(char, char))
        key("return")
        return until(23, "Ready")

    try:
        mon()
        for _ in range(30):
            mon("c 300000")
            if any(x.strip() == "A>" for x in screen()[0]):
                break
        else:
            raise AssertionError("CP/M prompt missing")
        for k in [
            "b",
            "+shift semicolon -shift",
            "return",
            *"sheet",
            "space",
            *"budget",
            "period",
            *"slk",
            "return",
        ]:
            key(k)
        # Sample while the grid is visibly incomplete, then at the input
        # prompt. Waiting for Ready alone would miss a cursor during paint.
        for _ in range(160):
            mon("c 20000")
            lines, attrs = screen()
            if attrs[80] == 0x20 and attrs[20 * 80] != 0x20:
                assert cursor_hidden(), "Cursor visible during grid paint"
                break
        else:
            raise AssertionError("Did not observe a partially painted worksheet")
        lines, attrs = until(23, "Ready")
        for _ in range(20):
            if not cursor_hidden():
                break
            mon("c 10000")
        else:
            raise AssertionError("Cursor still hidden at Ready")
        print("PASS PCE cursor hidden during grid paint and visible for input")
        assert (
            set(attrs[:70]) == {0x20}
            and set(attrs[80:84]) == {0x20}
            and set(attrs[84:95]) == {0x70}
        )
        for k, addr in [
            ("right", "B1"),
            ("down", "B2"),
            ("left", "A2"),
            ("up", "A1"),
            ("right", "B1"),
            ("down", "B2"),
        ]:
            key(k)
            lines, attrs = until(21, addr + "  ")
        assert set(attrs[175:186]) == {0x70} and set(attrs[164:175]) == {7}
        key("return")
        until(23, "Edit: 45")
        key("backspace")
        key("0")
        key("esc")
        until(23, "Ready")
        assert "45" in screen()[0][21]
        key("return")
        until(23, "Edit: 45")
        key("backspace")
        key("0")
        key("return")
        lines, _ = until(23, "Ready")
        assert "40" in lines[21] and "75" in lines[5], lines
        key("slash")
        until(23, "Go to")
        key("right")
        key("return")
        until(23, "Save as:")
        key("esc")
        until(23, "Ready")
        key("home")
        until(21, "A2  ")
        key("end")
        until(21, "F2  ")
        key("right")
        lines, attrs = until(21, "G2  ")
        assert lines[0].split() == list("BCDEFG") + ["..."], lines[0]
        assert lines[0].endswith("...") and len(lines[0]) == 80
        assert set(attrs[:80]) == {0x20}
        key("home")
        until(21, "B2  ")
        key("left")
        lines, _ = until(21, "A2  ")
        assert lines[0].split() == list("ABCDEF") + ["..."], lines[0]
        worksheet_command("goto f20")
        key("down")
        lines, _ = until(21, "F21  ")
        assert lines[1][:4].strip() == "2" and lines[20][:4].strip() == "21"
        worksheet_command("goto f2")
        key("up")
        lines, _ = until(21, "F1  ")
        assert lines[1][:4].strip() == "1" and lines[20][:4].strip() == "20"
        key("down")
        until(21, "F2  ")
        print("PASS one-cell scrolling at all four edges and 80-column header")
        key("pagedown")
        until(21, "F22  ")
        key("pageup")
        until(21, "F2  ")
        key("home")
        until(21, "A2  ")
        key("+ctrl b -ctrl")
        until(23, "Range A2:A2")
        key("right")
        until(23, "Range A2:B2")
        key("down")
        until(23, "Range A2:B3")
        key("+ctrl c -ctrl")
        until(22, "Copied")
        key("down")
        until(21, "B4  ")
        key("right")
        until(21, "C4  ")
        key("+ctrl v -ctrl")
        until(22, "Pasted")
        lines, _ = screen()
        assert "Food" in lines[4] and "Travel" in lines[5], lines
        key("+ctrl x -ctrl")
        until(22, "Cut")
        assert screen()[0][21].strip() == "C4"
        key("down")
        until(21, "C5  ")
        key("+ctrl v -ctrl")
        until(21, "C5  Food")
        key("delete")
        until(23, "Ready")
        until(21, "C5", exact=True)
        key("right")
        until(21, "D5  20")
        key("+ctrl h -ctrl")
        until(23, "Ready")
        until(21, "D5", exact=True)
        print("PASS range clipboard, Home/End/PgUp/PgDn, Del and Ctrl-H")
        print(
            "PASS PCE header and selection attributes, four arrows, edit/cancel/commit, formula recalculation and command selection"
        )
        worksheet_command("goto b2")
        worksheet_command("freeze")
        worksheet_command("width 15")
        worksheet_command("split v")
        lines, attrs = worksheet_command("goto z255")
        assert "Z" in lines[0][:40].split() and "B" in lines[0][40:], lines[0]
        assert lines[1][:4].strip() == "1" and lines[20][:4].strip() == "255"
        key("right")
        lines, _ = until(21, "AA255", exact=True)
        assert "AA" in lines[0][:40].split() and "B" in lines[0][40:], lines[0]
        lines, _ = worksheet_command("goto az255")
        assert lines[0][:40].split() == ["A", "AY", "AZ"], lines[0]
        assert lines[21] == "AZ255", lines[21]
        print("PASS PCE scrolling across Z/AA and frozen headings at AZ255")
        lines, _ = worksheet_command("pane")
        assert lines[21].startswith("B2  40"), lines[21]
        print("PASS PCE column widths, frozen titles and independent panes")
        worksheet_command("split off")
        lines, _ = worksheet_command("save view.slk")
        assert "Saved" in lines[22], lines
        worksheet_command("load budget.slk")
        lines, _ = worksheet_command("goto z255")
        assert lines[1][:4].strip() == "236" and "A" not in lines[0], lines
        lines, _ = worksheet_command("load view.slk")
        assert lines[21].startswith("A1  Item") and "Amount" in lines[1], lines
        lines, _ = worksheet_command("goto b255")
        assert lines[1][:4].strip() == "1" and lines[20][:4].strip() == "255", lines
        assert lines[0].index("B") == 22, lines[0]
        print("PASS PCE saved column width and frozen titles after reload")

        worksheet_command("load budget.slk")
        worksheet_command("split v")
        worksheet_command("sync on")

        def page(key_name, address, screen_row, left, right):
            key(key_name)
            lines, _ = until(21, address + "  ")
            actual = lines[screen_row]
            assert (int(actual[:4]), int(actual[40:44])) == (left, right), lines

        page("pagedown", "A21", 1, 21, 21)
        page("pageup", "A1", 1, 1, 1)
        worksheet_command("goto b2")
        worksheet_command("freeze")
        worksheet_command("sync off")
        worksheet_command("goto b100")
        worksheet_command("pane")
        worksheet_command("sync on")
        page("pagedown", "B21", 2, 101, 21)
        page("pageup", "B2", 2, 82, 2)
        worksheet_command("goto b250")
        page("pagedown", "B255", 2, 237, 237)
        assert screen()[0][1][:4].strip() == "1"
        print("PASS PCE linked paging in both directions, offsets, frozen rows and bottom edge")

        # Left wraps to Export. Exercise the last menu column on the real
        # 80-column screen, then inspect the native name offered by Save.
        worksheet_command("save last.slk")
        key("slash")
        until(23, "Go to")
        key("left")
        until(22, "Write CSV or TSV")
        key("return")
        until(23, "Export file")
        for k in ["c", "o", "p", "y", "period", "c", "s", "v", "return"]:
            key(k)
        until(22, "Exported")
        until(23, "Ready")
        lines, _ = worksheet_command("load copy.csv")
        assert "Loaded" in lines[22] and "Item" in lines[21], lines
        key("slash")
        until(23, "Go to")
        key("right")
        until(22, "Write a SYLK worksheet")
        key("return")
        until(23, "Save as: copy.SLK")
        key("return")
        until(22, "Saved")
        print("PASS PCE Export menu, CSV reload and suggested SYLK name")
    finally:
        proc.kill()
        proc.wait()
        os.close(m)
        os.close(s)
