"""Regenerate the bootstrap from parser.y using an explicitly supplied YACC.CMD."""
from pathlib import Path
import subprocess
import sys
import tempfile


def generate(binary):
    if not binary:
        raise SystemExit("Set YACC_CMD to a CP/M-86 YACC.CMD")
    with tempfile.TemporaryDirectory() as work:
        d = Path(work)
        (d / "yacc.cmd").write_bytes(Path(binary).read_bytes())
        (d / "parser.y").write_bytes(Path("parser.y").read_bytes())
        run = subprocess.run(["emu2", "yacc.cmd", "parser.y"], cwd=d,
                             capture_output=True, check=True, timeout=30)
        if (run.stdout + run.stderr).strip():
            raise SystemExit((run.stdout + run.stderr).decode("ascii"))
        data = (d / "ytab.c").read_bytes().rstrip(b"\x1a\0")
        if b"yyparse()" not in data or b"$A" in data:
            raise SystemExit("Incomplete generated parser")
        # The classic skeleton tests one element past the last usable
        # slot. Keep this adjustment local to the checked-in Lex parser.
        data = data.replace(b"++yyps> &yys[YYMAXDEPTH]", b"++yyps>= &yys[YYMAXDEPTH]")
        lines = data.replace(b"\r", b"").splitlines()
        return b"/* Generated from parser.y by YACC.CMD. See make regen. */\n" + b"\n".join(
            line.rstrip() for line in lines
        ) + b"\n"


if __name__ == "__main__":
    Path("parser.c").write_bytes(generate(sys.argv[1]))
