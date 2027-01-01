"""Regenerate gram.c and token.h from gram.y using an explicitly supplied YACC.CMD."""
from pathlib import Path
import subprocess
import sys
import tempfile

CONFLICTS = b"conflicts: 95 shift/reduce"   # the grammar's own, as in Unix awk


def text(raw):
    lines = raw.rstrip(b"\x1a\0").replace(b"\r", b"").splitlines()
    return b"/* Generated from gram.y by YACC.CMD. See make regen. */\n" + b"\n".join(
        line.rstrip() for line in lines) + b"\n"


def generate(binary):
    if not binary:
        raise SystemExit("Set YACC_CMD to a CP/M-86 YACC.CMD")
    with tempfile.TemporaryDirectory() as work:
        d = Path(work)
        (d / "yacc.cmd").write_bytes(Path(binary).read_bytes())
        (d / "gram.y").write_bytes(Path("gram.y").read_bytes())
        run = subprocess.run(["emu2", "yacc.cmd", "-d", "gram.y"], cwd=d,
                             capture_output=True, check=True, timeout=60)
        if (run.stdout + run.stderr).strip() != CONFLICTS:
            raise SystemExit((run.stdout + run.stderr).decode("ascii"))
        files = {f.name.lower(): f.read_bytes() for f in d.iterdir()}
        parser = files["ytab.c"]
        if b"yyparse()" not in parser or b"$A" in parser:
            raise SystemExit("Incomplete generated parser")
        # The classic skeleton tests one element past the last usable
        # slot, as devel/lex/regen.py also corrects for its parser.
        overflow = b"++yyps> &yys[YYMAXDEPTH]"
        if parser.count(overflow) != 1:
            raise SystemExit("Parser skeleton changed")
        parser = parser.replace(overflow, b"++yyps>= &yys[YYMAXDEPTH]")
        return text(parser), text(files["ytab.h"])


if __name__ == "__main__":
    parser, tokens = generate(sys.argv[1])
    Path("gram.c").write_bytes(parser)
    Path("token.h").write_bytes(tokens)
