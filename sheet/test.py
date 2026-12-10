"""Exercise the shipped CMD in a disposable CP/M drive."""
from pathlib import Path
import subprocess
import tempfile

cmd = Path(__file__).resolve().with_name("sheet.cmd")


def run(folder, commands, *args):
    result = subprocess.run(["emu2", str(cmd), *args], cwd=folder,
                            input=commands.encode(), capture_output=True,
                            timeout=20, check=True)
    return result.stdout


with tempfile.TemporaryDirectory() as folder:
    root = Path(folder)
    (root / "bad.slk").write_bytes(b"ID;PTEST\r\nC;X1;Y1;K999\r\nBAD\r\n")
    output = run(root, "10\n/down\n2\n/goto B1\n=A1>A2\n/goto Z255\n'Q;\"A\"\n/save TEST.SLK\n/quit\n")
    saved = (root / "test.slk").read_bytes()
    assert b"SUM(R1C1:R2C1)" in saved and b'K"Q;;""A"""' in saved, saved
    output = run(root, "/load BAD.SLK\n/goto B1\n/save COPY.SLK\n/quit\n", "TEST.SLK")
    assert b"Invalid or unsupported" in output and b"12.00000" in output, output[-2000:]
    assert (root / "copy.slk").read_bytes() == saved
    output = run(root, "=B1\n/goto B1\n=A1\n/quit!\n")
    assert b"#CYCLE" in output
print("SHEET: formula, cycle, last cell, SYLK round trip and failed-load rollback passed")
