"""Check the CP/M executable, failure-injection build and persisted bytes."""
import os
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
    standard = b"first\r\nlast\x1aSTALE"
    fixtures = {32: b"a"*999 + b"\n" + b"b"*998,
                33: b"first", 36: None, 37: None, 38: b"first\nlast",
                39: b"aa\na", 40: b"a\r\n" + b"a"*1024, 41: b"a"*1024,
                34: b"a"*2048, 42: b"first", 43: None, 44: b"one_two,  a a\r\n\r\na a"}
    outputs = {0: b"saved\r\nlast\x1a", 31: b"first\r\nlast\x1a",
               32: fixtures[32].replace(b"\n", b"\r\n"), 33: b"xyfirst",
               34: b"\r\na\r\n"*50 + b"a"*1998,
               36: b"", 37: b"", 39: b"\r\n"}
    modes = [0, 1, 2, 10, 11, 12, 13, 16, 17, 31, 32, 33, 34, 36, 37, 38, 39, 40, 41, 42, 43, 44]
    for mode in modes:
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            target = folder / "edit.txt"
            data = fixtures.get(mode, standard)
            if data is not None:
                target.write_bytes(data)
            if mode == 42:
                # A NUL is invalid before the first CP/M text terminator.
                (folder / "bad.txt").write_bytes(b"partial\r\nbad\x00text")
            out = run("tests/work/testfile.cmd", [str(mode)], folder)
            assert b"EDIX PASS" in out and b"FAIL" not in out, (mode, out)
            if mode == 43:
                assert not target.exists()
            else:
                assert target.read_bytes() == outputs.get(mode, data), mode
            if mode == 42:
                assert (folder / "copy.txt").read_bytes() == b"first"
                assert not (folder / "new.txt").exists()
                copies = [f.read_bytes() for f in folder.glob("*.tmp")]
                assert copies == [b"Yfirst", b"Yfirst"], copies
    # Mode 35 is the DOS read-only attribute test. EDIX has no such mode.
    with tempfile.TemporaryDirectory() as work:
        for invalid in ("35", "99", "abc"):
            out = run("tests/work/testfile.cmd", [invalid], Path(work))
            assert b"FAIL:" in out and b"EDIX PASS" not in out, (invalid, out)
    print(f"{len(modes)} document, allocation and I/O cases passed")


def editor_case(folder, keys, args=("B:EDIT.TXT",), version="3.1"):
    out = run("edix.cmd", list(args), folder, version, keys)
    assert b"F1 Help" in out and b"\x1bm\x1bE" in out, out[-400:]
    return out


def commands():
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        target = folder / "edit.txt"
        target.write_bytes(b"one One one")
        out = editor_case(folder, b"\x04one\x0c\x0c\r\x0e\x10\x14one\rX\r" + UNDO + b"\x12one\x13\ry\r\x13\x11")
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
        out = editor_case(folder, b"\x02" + END + b"\x18\x16" + UNDO + b"\x13\x11")
        assert b"Cut." in out and b"Undone." in out
        assert target.read_bytes() == b""
        # Open and Save As run through prompts in the production binary.
        out = editor_case(folder, b"\x0fB:EDIT.TXT\r\x01B:COPY.TXT\r\x11", ())
        assert (folder / "copy.txt").read_bytes() == target.read_bytes()
        target.write_bytes(b"A"*80 + b"BC")
        out = editor_case(folder, END + b"!\x13\x11")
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
        out = editor_case(folder, keys + b"\x13\x11")
        assert b"Undone." in out and target.read_bytes() == b"acd"
    print("8 production editing scenarios passed")


def navigation_and_review():
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        target = folder / "edit.txt"
        target.write_bytes(b"first\r\nsecond")
        # An out-of-range five-digit input must not wrap to a valid 16-bit row.
        out = editor_case(folder, b"\x072\r\x0765537\r\x0bX\x0b!\x13\x11")
        assert b"Enter a line from 1 to 2." in out and b"EDIX OVR" in out
        assert target.read_bytes() == b"first\r\nX!econd"
        target.write_bytes(b"One one\r\nONE one")
        review = b"\x17one\rX\r"
        # Open F1-equivalent help at a match. Y, N, All are one undo unit.
        out = editor_case(folder, review + b"\x0c\x0cyNa" + UNDO + b"\x13\x11")
        assert b"Ctrl-W" in out and b"3 replacements." in out and b"Undone." in out
        assert target.read_bytes() == b"One one\r\nONE one"
        out = editor_case(folder, review + b"y\x11" + review + b"ynA\x13\x11")
        assert b"Replace cancelled." in out and b"3 replacements." in out
        assert target.read_bytes() == b"X one\r\nX X"
        out = editor_case(folder, b"\x17x\x13\rZ\r\x11")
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
        out = editor_case(folder, END + b"\x11")
        frame = out.split(b"\x1bn")[2].split(b"\x1bm")[0]
        assert frame.count(b"\x1bY") == 2 and b"\x1bY6 " in frame
        assert frame.endswith(b"\x1bY n") and source[:78] not in frame

        out = editor_case(folder, b"\x06" + b"a"*63 + b"Z\x11\x11")
        assert b"Find (ignore case): " + b"a"*58 + b"Z" in out

        for answer in (b"N", b"\x13"):
            other = folder / "other.txt"
            other.write_bytes(b"other")
            out = editor_case(folder, b"\x01B:OTHER.TXT\r" + answer + b"\x11")
            recovery, = folder.glob("*.tmp")
            notice = b"Copy: " + recovery.name.upper().encode() + b"."
            assert notice + b" Ctrl-S replaces." in out
            if answer == b"N":
                assert notice + b" Save cancelled." in out
            assert recovery.read_bytes() == source
            assert other.read_bytes() == (b"other" if answer == b"N" else source)
            recovery.unlink()

        out = editor_case(folder, b"\x0f3/B:EDIT.TXT\r\x013/B:COPY.TXT\r\x11", ())
        assert b"Invalid filename." not in out
        assert (folder / "copy.txt").read_bytes() == source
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
    for data in (b"\x00bad", b"first\r\npre\x00KEEP", b"x"*32767):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            target = folder / "edit.txt"
            target.write_bytes(data)
            out = run("edix.cmd", ["B:EDIT.TXT"], folder)
            assert b"Cannot load complete" in out and target.read_bytes() == data
    print("3 invalid-file startup cases passed")


if __name__ == "__main__":
    diagnostics()
    commands()
    navigation_and_review()
    console_regressions()
    lengths()
    rejected()
