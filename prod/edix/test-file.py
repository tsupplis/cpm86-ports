"""Check the CP/M executable, failure-injection build and persisted bytes."""
import os
import re
from pathlib import Path
import tempfile

from drive import capture

ROOT = Path(__file__).resolve().parent

# Host terminal sequences translated by emu2 into BIOS keystrokes.
END = b"\x1b[F"
RIGHT = b"\x1b[C"
DELETE = b"\x1b[3~"
BACKSPACE = b"\x7f"
UNDO = b"\x1a"


def run(program, args, folder, version="3.1", keys=None):
    env = dict(os.environ, EMU2_DRIVE_B=str(folder), EMU2_CPM_VER=version)
    output, _, _ = capture(ROOT / program, args, folder, env, keys)
    return output


def diagnostics():
    # Each case: the file it starts with, or None, and the file it leaves.
    # Bytes after Ctrl-Z stand for the padding of a CP/M text file.
    lines = b"first\r\nlast\x1aSTALE"
    mixed = b"a"*999 + b"\n" + b"b"*998
    long = b"a" * 2048
    same = object()
    cases = {
        "loadmem": (lines, same), "loaderr": (lines, same),
        "save": (lines, b"saved\r\nlast\x1a"), "saveclos": (lines, same), "savewrit": (lines, same),
        "resave": (b"first", b"xyfirst"),
        "newfile": (None, b""), "newtaken": (None, b""), "switch": (b"first", same),
        "clipfail": (lines, b"first\r\nlast\x1a"), "largecut": (mixed, mixed.replace(b"\n", b"\r\n")),
        "typing": (b"first", b"abfirst"), "erase": (b"first", same), "growth": (None, None),
        "undotype": (long, same), "search": (long, same),
        "split": (long, b"\r\na\r\n"*50 + b"a"*1998),
        "delete": (b"first\nlast", same), "undofail": (b"first\nlast", same),
        "replace": (b"aa\na", b"\r\n"), "oversize": (b"a\r\n" + b"a"*1024, same),
        "wrap": (b"a"*1024, same), "review": (b"one_two,  a a\r\n\r\na a", same),
    }
    # Every case must be listed, except capacity, which measures by hand.
    source = (ROOT / "tests/testfile.c").read_text()
    names = set(re.findall(r'^    \{"(\w+)", \w+, [01]\}', source, re.M))
    assert names == {name.upper() for name in [*cases, "capacity"]}, names
    for name, (before, after) in cases.items():
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            target = folder / "edit.txt"
            if before is not None:
                target.write_bytes(before)
            # A NUL is invalid before the first CP/M text terminator.
            (folder / "bad.txt").write_bytes(b"partial\r\nbad\x00text")
            out = run("tests/work/testfile.cmd", [name.upper()], folder)
            assert b"TEST PASS" in out and b"FAIL" not in out, (name, out)
            found = target.read_bytes() if target.exists() else None
            assert found == (before if after is same else after), (name, found and found[:80])
            if name == "switch":
                assert (folder / "copy.txt").read_bytes() == b"first"
                assert not (folder / "new.txt").exists()
            assert not list(folder.glob("*.tmp")), name
    with tempfile.TemporaryDirectory() as work:
        out = run("tests/work/testfile.cmd", ["unknown"], Path(work))
        assert b"FAIL:" in out and b"TEST PASS" not in out, out
    print(f"{len(cases)} document, allocation and I/O cases passed")


def editor_case(folder, keys, args=("B:EDIT.TXT",), version="3.1"):
    out = run("edix.cmd", list(args), folder, version, keys)
    assert b"F1 Help" in out and b"\x1bm\x1bE" in out, out[-400:]
    return out


def commands():
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        target = folder / "edit.txt"
        target.write_bytes(b"one One one")
        out = editor_case(folder, [b"\x04one\x0c\x0c\r\x0e\x10\x14one\rX\r", UNDO + b"\x12one\x13\ry\r", b"\x13\x11"])
        # A CP/M console scrolls immediately on writing the bottom-right
        # cell with wrap enabled. Check the mode around the full help frame.
        title = out.index(b"\x1bY  \x1bpEDIX Help")
        footer = out.index(b"\x1bY7 \x1bpF1 or Esc to return", title)
        assert b"\x1bw" in out[:title] and b"\x1bv" not in out[:footer]
        assert b"\x1bv\x1bm\x1bE" in out[footer:]
        page = out[title:footer]
        for label in (b"Alt-B / Alt-F   Prev/next word (CP/M)", b"Ctrl-B then move  Select text",
                      b"Ctrl-J          Page down", b"Ctrl-W          Review each replacement",
                      b"Y / N / A     Replace / skip / all"):
            assert label in page, (label, page)
        assert b"3 replacements." in out
        assert target.read_bytes() == b"y One y"
        # Start a selection, cut it, paste it at End, then undo the paste.
        out = editor_case(folder, [b"\x02" + END + b"\x18", b"\x16" + UNDO, b"\x13\x11"])
        assert b"Cut." in out and b"Undone." in out
        assert target.read_bytes() == b""
        # Open and Save As run through prompts in the production binary.
        out = editor_case(folder, b"\x0fB:EDIT.TXT\r\x01B:COPY.TXT\r\x11", ())
        assert (folder / "copy.txt").read_bytes() == target.read_bytes()
        target.write_bytes(b"A"*80 + b"BC")
        out = editor_case(folder, [END + b"!", b"\x13\x11"])
        assert b"\x1bY  " + b"A"*80 in out and b"\x1bY! BC" in out
        assert target.read_bytes() == b"A"*80 + b"BC!"
        # Match starts and cursor ends differ: repeat must visit overlapping hits.
        target.write_bytes(b"AAA aa")
        editor_case(folder, b"\x06aa\r\x0e!\x13\x11")
        assert target.read_bytes() == b"A! aa"
        target.write_bytes(b"ABC abc")
        editor_case(folder, b"\x06abc\x13\r\x06\r!\x13\x11")
        assert target.read_bytes() == b"ABC !"
        target.write_bytes(b"AbC abc")
        editor_case(folder, b"\x06abc\r\x0e\x10\x06x\x11\x12abc\rX\x11!\x13\x11")
        assert target.read_bytes() == b"! abc"
        # Del removes b, then Backspace removes c and Ctrl-Z restores it.
        # Move between the unbound Ctrl-U and Ctrl-E so mistakenly undoing
        # and deleting again cannot produce the correct final text.
        target.write_bytes(b"abcd")
        keys = RIGHT + DELETE + b"\x15" + RIGHT + b"\x05" + BACKSPACE + UNDO
        out = editor_case(folder, [keys, b"\x13\x11"])
        assert b"Undone." in out and target.read_bytes() == b"acd"
    print("8 production editing scenarios passed")


def navigation_and_review():
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        target = folder / "edit.txt"
        target.write_bytes(b"first\r\nsecond")
        # An out-of-range five-digit input must not wrap to a valid 16-bit row.
        out = editor_case(folder, [b"\x072\r\x0765537\r", b"\x0bX", b"\x0b!\x13\x11"])
        assert b"Enter a line from 1 to 2." in out and b"EDIX OVR" in out
        assert target.read_bytes() == b"first\r\nX!econd"
        target.write_bytes(b"One one\r\nONE one")
        review = b"\x17one\rX\r"
        # Open F1-equivalent help at a match. Y, N, All are one undo unit.
        out = editor_case(folder, [review + b"\x0c\x0cyNa", UNDO, b"\x13\x11"])
        assert b"Ctrl-W" in out and b"3 replacements." in out and b"Undone." in out
        assert target.read_bytes() == b"One one\r\nONE one"
        out = editor_case(folder, [review + b"y\x11", review + b"ynA", b"\x13\x11"])
        assert b"Replace cancelled." in out and b"3 replacements." in out
        assert target.read_bytes() == b"X one\r\nX X"
        out = editor_case(folder, [b"\x17x\x13\rZ\r", b"\x11"])
        assert b"Review (exact case)" in out and b"0 replacements." in out
    print("4 go-to, overwrite and interactive replacement scenarios passed")


def console_regressions():
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        assert b"KEYS PASS" in run("tests/work/testkeys.cmd", [], folder)
        target = folder / "edit.txt"
        source = (b"0123456789"*7 + b"abcdefgh\r\n") * 30
        target.write_bytes(source)

        # End changes the caret and status. Only row 22 needs repainting.
        out = editor_case(folder, [END, b"\x11"])
        frame = out.split(b"\x1bn")[2].split(b"\x1bm")[0]
        assert frame.count(b"\x1bY") == 2 and b"\x1bY6 " in frame
        assert frame.endswith(b"\x1bY n") and source[:78] not in frame

        out = editor_case(folder, b"\x06" + b"a"*63 + b"Z\x11\x11")
        assert b"Find (ignore case): " + b"a"*58 + b"Z" in out

        for answer in (b"N", b"\x13"):
            other = folder / "other.txt"
            other.write_bytes(b"other")
            out = editor_case(folder, [b"\x01B:OTHER.TXT\r" + answer, b"\x11"])
            assert not list(folder.glob("*.tmp"))
            notice = b"File exists."
            assert notice + b" Ctrl-S replaces." in out
            if answer == b"N":
                assert notice + b" Save cancelled." in out
            assert other.read_bytes() == (b"other" if answer == b"N" else source)

        out = editor_case(folder, b"\x0f3/B:EDIT.TXT\r\x013/B:COPY.TXT\r\x11", ())
        assert b"Invalid filename." not in out
        assert (folder / "copy.txt").read_bytes() == source
        # Invalid prompts must leave a dirty document and its name alone.
        out = editor_case(folder, [b"x\x0f256/B:BAD\r", b"\x01B:*.TXT\r", b"\x13\x11"])
        assert out.count(b"Invalid filename.") >= 2 and b"Discard changes" not in out
        assert target.read_bytes() == b"x" + source
        for invalid in ("dir/file", "3//name", "256/B:file", "3/B:"):
            assert b"Invalid parameter" in run("edix.cmd", [invalid], folder)
    print("Queued keys, redraw, long Find, recovery notices and user-area names passed")


def lengths():
    for version in ("2.2", "3.1"):
        for size in (0, 1, 127, 128, 129, 255, 256):
            with tempfile.TemporaryDirectory() as work:
                folder = Path(work)
                target = folder / "edit.txt"
                data = b"x"*size
                # With no byte-count metadata an existing text file ends at Ctrl-Z.
                source = data if version == "3.1" else data + b"\x1a"
                target.write_bytes(source)
                editor_case(folder, b"\x01B:COPY.TXT\r\x11", version=version)
                expected = source
                if version == "2.2":
                    expected = source.ljust((len(source)+127)//128*128, b"\x1a")
                assert (folder / "copy.txt").read_bytes() == expected, (version, size)
                assert target.read_bytes() == source
    print("14 exact-length and record-based copy cases passed")


def rejected():
    cases = ((b"\x00bad", b"Not a text file."), (b"first\r\npre\x00KEEP", b"Not a text file."),
             (b"x"*32767, b"Not enough memory."), (b"\r\n"*5461, b"Not enough memory."))
    for data, reason in cases:
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            target = folder / "edit.txt"
            target.write_bytes(data)
            out = run("edix.cmd", ["B:EDIT.TXT"], folder)
            assert b"EDIX: " + reason in out and target.read_bytes() == data, out
    print(f"{len(cases)} invalid-file startup cases passed")


if __name__ == "__main__":
    diagnostics()
    commands()
    navigation_and_review()
    console_regressions()
    lengths()
    rejected()
