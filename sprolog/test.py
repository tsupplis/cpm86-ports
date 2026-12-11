"""Exercise the production CMD through its normal startup and query loop."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent
QUERY = b"(composer_period beethoven X)\ny\nn\n(quit)\n"

for label, ending, argument in (
    ("LF", b"", "exampl1.spr"),
    ("uppercase command line", b"", "EXAMPL1.SPR"),
    ("record padding", bytes(64), "EXAMPL1.SPR"),
    ("CP/M terminator and drive prefix", b"\x1agarbage", "B:EXAMPL1.SPR"),
):
    with tempfile.TemporaryDirectory() as work:
        for name in ("sprolog.ini", "examples/exampl1.spr"):
            source = ROOT / name
            (Path(work) / source.name).write_bytes(source.read_bytes() + ending)
        (Path(work) / "SPROLOG.CMD").write_bytes((ROOT / "sprolog.cmd").read_bytes())
        result = subprocess.run(["emu2", "SPROLOG.CMD", argument],
                                env=dict(os.environ, EMU2_DRIVE_B=work),
                                cwd=work, input=QUERY, capture_output=True, timeout=10,
                                check=True)
        output = result.stdout + result.stderr
        answers = [line for line in output.splitlines() if line.startswith(b"X =")]
        assert answers == [b"X = classical", b"X = romantic"], (label, output)
        assert b"Bye ..." in output and b"error" not in output.lower(), (label, output)
        print(f"PASS {label}: startup, two solutions, quit")

# A successful ground goal reaches the marker. Merely returning to the
# prompt would also happen for a failed goal or a partially loaded file.
EXAMPLES = {
    "exampl1": "(composer_period beethoven romantic)",
    "exampl2": "(japanese_car_percentage greece 49.2)",
    "exampl3": "(density petroleum 0.80)",
    "exampl4": "(hello_world)",
    "exampl5": "(evaluate (4 times (5 plus 6)) 44)",
    "exampl6": "(demo6_1)",
    "exampl7": "(north_american murray)",
    "exampl8": "(last_member (a b c) c)",
    "exampl9": '(alternative_consult_1 "extra.spr")(trial ok)',
    "exampl10": "(lives_in edmund europe)",
    "exampl11": "(enum 1 1 3 2 (eq 2 2))",
    "exampl12": "(entree carrots 400)",
    "exampl13": "(parse (edmund sleeps) X)",
    "exampl14": "(journey paris blois (paris orleans blois) 150)",
    "help": "(help cut)",
    "make": "(execute_actions ())",
    "verif": "(unsatisfiable (absent_predicate z))",
    "xread": "(reverse (a b c) (c b a))",
}
assert set(EXAMPLES) == {p.stem for p in (ROOT / "examples").glob("*.spr")}

with tempfile.TemporaryDirectory() as work:
    folder = Path(work)
    (folder / "sprolog.ini").write_bytes((ROOT / "sprolog.ini").read_bytes())
    (folder / "extra.spr").write_text("(trial ok)\n")
    for name, goals in {
        **EXAMPLES,
        "database": "(assertz (trial remove))(retract (trial remove))(not (trial remove))",
        "bindings": "(composer_period beethoven X)(eq X romantic)",
    }.items():
        source = name if name in EXAMPLES else "exampl1"
        filename = source + ".spr"
        (folder / filename).write_bytes((ROOT / "examples" / filename).read_bytes())
        (folder / "query.ini").write_text('(' + goals + '(writes "TEST PASSED")(quit))\n')
        result = subprocess.run(["emu2", str(ROOT / "sprolog.cmd"), filename.upper()],
                                cwd=folder, input=b"(quit)\n", capture_output=True,
                                timeout=10, check=True)
        output = result.stdout + result.stderr
        assert b"TEST PASSED" in output and b"error" not in output.lower(), (name, output)
        if name == "exampl6":
            assert b"success_goal4haha" in output and b"success_goal5" not in output
        print("PASS", name)

# A bare launch must load the startup library before accepting a query.
with tempfile.TemporaryDirectory() as work:
    folder = Path(work)
    (folder / "sprolog.ini").write_bytes((ROOT / "sprolog.ini").read_bytes())
    result = subprocess.run(["emu2", str(ROOT / "sprolog.cmd")], cwd=folder,
                            input=b'(eq ready ready)\n(quit)\n', capture_output=True,
                            timeout=10, check=True)
    assert b"yes" in result.stdout.split() and b"Bye ..." in result.stdout, result.stdout
    print("PASS command line without files")

    # Read the second file from a different drive and check clause load order.
    other = folder / "drive_b"
    other.mkdir()
    (folder / "one.spr").write_text("(loaded first)\n")
    (other / "two.spr").write_text("(loaded second)\n")
    result = subprocess.run(["emu2", str(ROOT / "sprolog.cmd"), "ONE.SPR", "B:TWO.SPR"],
                            cwd=folder, env=dict(os.environ, EMU2_DRIVE_B=str(other)),
                            input=b"(loaded X)\ny\nn\n(quit)\n", capture_output=True,
                            timeout=10, check=True)
    answers = [line for line in result.stdout.splitlines() if line.startswith(b"X =")]
    assert answers == [b"X = first", b"X = second"], result.stdout
    print("PASS multiple uppercase command-line files in order across drives")

    # Repeated rejected steps used to consume the guest stack and lose the
    # continuation. Check the subsequent goal, since the old CMD could exit 0.
    (folder / "query.ini").write_text('((trace)(writes "TRACE RESUMED")(quit))\n')
    retries = 9000
    result = subprocess.run(["emu2", str(ROOT / "sprolog.cmd")], cwd=folder,
                            input=b"?" + b"P" * retries + b"n", capture_output=True,
                            timeout=10, check=True)
    assert b"Enter to see next step" in result.stdout
    assert result.stdout.count(b"Cannot reverse step just here") == retries
    assert b"TRACE RESUMED" in result.stdout
    print("PASS tracer help, rejected reverse steps and resumed execution")

# A failed consult must leave the existing predicate intact. Its valid
# prefix must never become visible, even after returning to the query loop.
with tempfile.TemporaryDirectory() as work:
    folder = Path(work)
    (folder / "sprolog.ini").write_bytes((ROOT / "sprolog.ini").read_bytes())
    (folder / "bad.spr").write_text("(trial staged)\n(unfinished item\n")
    (folder / "query.ini").write_text(
        '((assertz (trial original))(not (consult "bad.spr"))'
        '(trial original)(not (trial staged))(writes "left/*middle*/right")(quit))\n'
    )
    result = subprocess.run(["emu2", str(ROOT / "sprolog.cmd")], cwd=folder,
                            input=b"(quit)\n", capture_output=True, timeout=10, check=True)
    assert b"Parse error" in result.stdout and b"left/*middle*/right" in result.stdout, result.stdout
    print("PASS failed consult preserves clauses and quoted comment delimiters")
