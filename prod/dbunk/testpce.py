"""Check DBUNK.CMD in PCE and verify the ejected DBF and NDX independently."""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from test import records, session

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from pceguest import Guest


def run(*args):
    subprocess.run(args, cwd=ROOT, timeout=30, check=True)


def exercise(guest):
    def key(name, pattern):
        guest.monitor("key " + name)
        return guest.until(pattern)

    def submit(command):
        # Wait for the prompt to echo each character. CP/M-86 can drop
        # typeahead during a refresh, particularly on longer commands.
        for i, char in enumerate(command, 1):
            guest.type(char)
            guest.until(r"^\. " + re.escape(command[:i].rstrip()) + r"$")
        guest.type("\n")

    guest.until(r"^\s*0?A>\s*$")
    guest.type("b:\n")
    guest.until(r"^\s*0?B>\s*$")
    guest.type("dbunk\n")
    guest.until(r"^\.\s*$")
    submit("help append")
    guest.until(r"APPEND \[BLANK\]")
    key("end", "return to CP/M")
    key("home", "Define fields")
    key("pagedown", "Quote text")
    key("esc", r"^\.\s*$")
    submit("create scratch")
    guest.until("Ctrl-W Create")
    key("esc", r"^\.\s*$")
    submit("create ledger")
    guest.until("Ctrl-W Create")

    def declaration(line):
        for i, char in enumerate(line, 1):
            guest.type(char)
            guest.until("Field> " + re.escape(line[:i].rstrip()) + " +│")

    declaration("name c 15")
    key("return", "Fields 1 +16 / 4000 bytes")
    key("up", "Field> NAME C 15")
    key("backspace", "Field> NAME C 1 +│")
    guest.type("6")
    key("return", "Fields 1 +17 / 4000 bytes")
    declaration("name l")
    key("return", "Duplicate field")
    key("+ctrl u -ctrl", "Field> +│")
    declaration("fee n 8 2")
    key("return", "Fields 2 +25 / 4000 bytes")
    declaration("temp l")
    key("return", "Fields 3 +26 / 4000 bytes")
    key("up", "Field> TEMP L")
    key("+ctrl d -ctrl", "Fields 2 +25 / 4000 bytes")
    declaration("due d")
    key("return", "Fields 3 +33 / 4000 bytes")
    guest.until(r"3 +DUE +D +8 +0")
    key("+ctrl w -ctrl", r"^\.\s*$")
    submit("index on name to ledger")
    guest.until(r"index on name to ledger\n\.")
    submit("append")
    guest.until("New record 1")
    guest.type("ada")
    guest.until("ada ")
    key("down", "Field 2 of 3")
    guest.type("12")
    key("down", "Field 3 of 3")
    guest.type("20270131")
    guest.until("20270131")
    key("+ctrl w -ctrl", "New record 2")
    guest.type("ben")
    guest.until("ben ")
    key("+ctrl w -ctrl", "New record 3")
    guest.type("discard")
    guest.until("discard ")
    key("esc", r"^\.\s*$")
    submit("close")
    guest.until(r"^\. close\n\.")
    for command in ("use clients", "set index to names", "set order to index", "go top"):
        submit(command)
        screen = guest.until(r"^\. " + command + r"\n\.\s*$")
        assert "?" not in screen, screen
    submit("browse")
    guest.until("Arrows Move")
    key("pagedown", "Record 17 of 30")
    key("pageup", "Record 16 of 30")
    key("end", "Record 30 of 30")
    key("home", "Record 1 of 30")
    before = key("down", "Record 2 of 30").splitlines()
    # A field move without a column scroll changes only the status line.
    # Line 25 is the CP/M-86 clock, which ticks on its own.
    after = key("right", "Field 2 of 3").splitlines()
    changed = [i for i, rows in enumerate(zip(before[:24], after[:24])) if rows[0] != rows[1]]
    assert len(changed) == 1 and "Field 2 of 3" in after[changed[0]], changed
    key("return", "Ctrl-W Save")
    key("+ctrl u -ctrl", "Unsaved changes")
    guest.type("cancel")
    guest.until("cancel")
    screen = key("esc", "Arrows Move")
    assert "cancel" not in screen and "Dublin" in screen, screen

    key("return", "Ctrl-W Save")
    key("down", "Field 3 of 3")
    guest.type("20270229")
    key("+ctrl w -ctrl", "Invalid value")
    key("backspace", r"2027022 ")
    guest.type("8")
    key("up", "Field 2 of 3")
    key("up", "Field 1 of 3")
    key("+ctrl u -ctrl", r"NAME +C 10 +│")
    guest.type("zach")
    screen = key("+ctrl w -ctrl", "Arrows Move")
    assert "zach" in screen and "20270228" in screen, screen
    key("end", "Record 2 of 30")
    key("esc", r"^\.\s*$")
    submit("edit")
    guest.until("Ctrl-W Save")
    key("esc", r"^\.\s*$")
    submit("list")
    screen = guest.until("More")
    assert "#1 NAME=K00" in screen, screen
    key("space", "#2 NAME=zach")
    guest.until(r"^\.\s*$")
    submit("quit")
    guest.until(r"^\s*0?B>\s*$")
    guest.eject(1)


def check(work, system, image):
    shutil.copytree(ROOT / "rom", work / "rom")
    shutil.copyfile(ROOT / "ref" / image, work / "boot.img")
    cfg = (ROOT / (system + ".cfg")).read_text().split("disk {")[0]
    (work / "test.cfg").write_text(
        cfg.replace("sdl:lowpass=5000", "null")
        + 'disk { drive=0 type="auto" file="boot.img" }\n'
        + 'disk { drive=1 type="auto" file="prod.img" }\n'
    )
    lines = ["create clients", "NAME C 10", "CITY C 12", "DUE D", ""]
    for i in range(30):
        lines.extend(["append blank", f"replace name with K{i:02}", "replace city with Dublin"])
    session(work, *lines, "index on name to names", "quit")
    expected = records(work / "clients.dbf")
    expected[1] = b" zach      Dublin      20270228"
    raw, disk = work / "logical.img", work / "prod.img"
    order = ROOT / "tools" / "pack_floppy_order.py"
    run(sys.executable, "tools/pack_floppy_320.py", raw, "--format", "cpm86-320",
        "--boot", "ref/bootsect.bin", "--loader", "ref/loader.bin")
    run("cpmcp", "-f", "cpm86-320", raw, HERE / "dbunk.cmd", work / "clients.dbf",
        work / "names.ndx", "0:")
    run(sys.executable, order, "twist", raw, disk)
    guest = Guest(work)
    try:
        exercise(guest)
    finally:
        guest.close()
    run(sys.executable, order, "untwist", disk, raw)
    saved = work / "saved"
    saved.mkdir()
    for name in ("clients.dbf", "names.ndx", "ledger.dbf", "ledger.ndx"):
        run("cpmcp", "-f", "cpm86-320", raw, "0:" + name, saved / name)
    listing = subprocess.check_output(["cpmls", "-f", "cpm86-320", raw], cwd=ROOT, timeout=30)
    assert b"scratch.dbf" not in listing.lower()
    assert records(saved / "ledger.dbf") == [
        b" ada             " + b"   12.00" + b"20270131",
        b" ben" + b" " * 29,
    ]
    out = session(saved, "use ledger", "set index to ledger", "seek ben", "quit")
    assert any(line.startswith("#2 NAME=ben") for line in out), out
    assert records(saved / "clients.dbf") == expected
    out = session(saved, "use clients", "set index to names", "seek zach", "quit")
    assert any(line.startswith("#2 NAME=zach") for line in out), out


if __name__ == "__main__":
    for system, image in (("ccpm86", "ccpm86-3.1.img"), ("cpm86", "cpm86-1.1.img")):
        with tempfile.TemporaryDirectory() as directory:
            check(Path(directory), system, image)
            print("PASS", image, flush=True)
