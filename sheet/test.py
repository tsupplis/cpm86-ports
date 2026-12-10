"""Exercise the shipped CMD in a disposable CP/M drive."""
from pathlib import Path
import os
import pty
import subprocess
import tty
import tempfile

cmd = Path(__file__).resolve().with_name("sheet.cmd")


def run(folder, commands, *args):
    script = folder / "keys.txt"
    script.write_bytes(commands.encode())
    # emu2 injects scripted keystrokes through its console keyboard.
    master, slave = pty.openpty()
    try:
        tty.setraw(slave)
        result = subprocess.run(["emu2", "-s", str(script), str(cmd), *args],
                                cwd=folder, stdin=slave, capture_output=True,
                                timeout=20, check=True)
    finally:
        os.close(slave)
        os.close(master)
    return result.stdout


def check_layout(folder):
    frames = run(folder, "/goto A20\n/down\n/goto Z255\n/help\n/quit\n").split(b"\x1bE")[1:]
    expected = [(1, 1, "A"), (1, 20, "A"), (21, 21, "A"),
                (236, 255, "Z"), (236, 255, "Z")]
    header = b"\x1bb@\x1bcB"
    normal = b"\x1bbG\x1bc@"
    selected = b"\x1bb@\x1bcG"
    assert len(frames) == len(expected), len(frames)
    for frame, (first, active, col) in zip(frames, expected):
        head, body = frame.split(b"\x1bY! ", 1)
        assert head.startswith(header) and col.encode() in head.split(), head
        for offset in range(20):
            prefix = header + f"{first + offset:3d} ".encode() + normal
            if offset:
                prefix = b"\x1bY" + bytes([33 + offset, 32]) + prefix
            assert body.startswith(prefix), (first, offset)
            body = body[len(prefix):]
            fields, body = body.split(b"\x1bY", 1)
            body = b"\x1bY" + body
            if first + offset == active:
                index = 5 if col == "Z" else 0
                assert fields[11*index:].startswith(selected + b" "*11 + normal)
            assert fields.replace(selected, b"").replace(normal, b"") == b" "*66
        assert body.startswith(b"\x1bY5 \x1bK" + f"{col}{active}  ".encode())
        assert b"\x1bY6 \x1bKArrows move" in body
        assert b"\x1bY7 \x1bKReady" in body
    formula = "=" + "1+" * 34 + "10"
    out = run(folder, f"/goto Z255\n{formula}\n/quit!\n")
    assert b"\x1bY5 \x1bKZ255  " + formula.encode() in out
    assert len("Edit: " + formula) < 80


def check_operations(root):
    for name in ("budget", "weekly"):
        source = cmd.with_name(name + ".slk")
        (root / source.name).write_bytes(source.read_bytes())
    out = run(root, "/range\n\x02/quit\n")
    assert b"Range A1:A1" in out and out.count(b"Ready") == 2
    # Copy a formula down, then insert through its source range on both axes.
    out = run(root, "/goto B6\n\x03/down\n\x16/insrow\n/inscol\n"
                    "/save SHIFT.SLK\n/quit\n", "WEEKLY.SLK")
    assert b"Copied" in out and b"Pasted" in out
    saved = (root / "shift.slk").read_bytes()
    assert b"C;Y6;X3;EAVERAGE(R2C3:R4C3)" in saved
    assert b"C;Y8;X3;EAVERAGE(R3C3:R5C3)" in saved
    out = run(root, "/quit\n", "SHIFT.SLK")
    assert b"12.00000" in out and b"14.00000" in out
    out = run(root, "/goto C1\n=@IF(GT(B2,40),ROUND(12.345,2),1/0)\n"
                    "/save CALC.SLK\n/quit\n", "BUDGET.SLK")
    assert b"12.35000" in out
    assert b"12.35000" in run(root, "/quit\n", "CALC.SLK")
    out = run(root, "/goto C1\n=LOOKUP(2,A2:A4)\n/goto C2\n=NPV(0,B2:B4)\n"
                    "/save SERIES.SLK\n/quit\n", "WEEKLY.SLK")
    assert b"#ERROR" not in out
    out = run(root, "/quit\n", "SERIES.SLK")
    assert b"36.00000" in out
    assert b"12.00000" in out.split(b"\x1bY! ")[1].split(b"\x1bY")[0]
    out = run(root, "/goto Z255\n1\n/insrow\n/inscol\n/quit!\n")
    assert out.count(b"Insert would discard an occupied cell") == 2


with tempfile.TemporaryDirectory() as folder:
    root = Path(folder)
    check_operations(root)
    check_layout(root)
    output = run(root, "10\n\n5\x1b/\nB2\n/save EDIT.SLK\n/quit\n")
    # Esc cancels the tentative 105. Slash, Enter chooses Go to from the menu.
    assert b"Edit: 10" in output and b"Go to: " in output
    assert b"\x1bY5 \x1bKB2  " in output
    assert b"C;Y1;X1;K10\r\n" in (root / "edit.slk").read_bytes()
    (root / "bad.slk").write_bytes(b"ID;PTEST\r\nC;X1;Y1;K999\r\nBAD\r\n")
    output = run(root, "10\n/down\n2\n/goto B1\n=A1>A2\n/goto Z255\n'Q;\"A\"\n/save TEST.SLK\n/quit\n")
    saved = (root / "test.slk").read_bytes()
    assert b"SUM(R1C1:R2C1)" in saved and b'K"Q;;""A"""' in saved, saved
    output = run(root, "/load BAD.SLK\n/goto B1\n/save COPY.SLK\n/quit\n", "TEST.SLK")
    assert b"Invalid or unsupported" in output and b"12.00000" in output, output[-2000:]
    assert (root / "copy.slk").read_bytes() == saved
    output = run(root, "=B1\n/goto B1\n=A1\n/quit!\n")
    assert b"#CYCLE" in output
print("SHEET: 24-line layout, formula, cycle, last cell, SYLK round trip and failed-load rollback passed")
