"""Target-runtime load/save regressions, including memory and I/O failure."""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parent
for mode in [0, 1, 2, 3, *range(10, 32)]:
    with tempfile.TemporaryDirectory() as folder:
        wd = Path(folder)
        drive = wd / 'b'
        drive.mkdir()
        target = drive / 'EDIT.TXT'
        original = b'first\r\nlast\x1aSTALE\r\nTAIL'
        if mode in (17, 18):
            original = b'row\r\n'*65+b'\x1a'
        if mode == 19:
            original = b'X'*192+b'\x1a'
        if mode == 24:
            original = b'\tXYZ\r\n'+b'Q'*100+b'\r\nfollow\r\nkeep\x1a'
        if mode not in (26, 28, 30):
            target.write_bytes(original)
        (wd / 'EDIT.TXT').write_bytes(b'DEFAULT DRIVE')
        p = subprocess.run(['emu2', str(root / 'tests/testfile.cmd'), str(mode)],
                           cwd=wd, env=dict(os.environ, EMU2_DRIVE_B=str(drive)),
                           stdin=subprocess.DEVNULL, capture_output=True,
                           start_new_session=True, timeout=10)
        text = (p.stdout+p.stderr).decode('latin1')
        assert 'KILO PASS' in text and 'FAIL:' not in text, (mode, text)
        if mode == 24:
            assert '\x1bY! ' + 'Q'*80 + '\x1bY\x22 ' + 'Q'*20 in text, 'wrapped VT52 rows'
        if mode in (25, 26, 27, 29):
            if mode == 27:
                assert not target.exists()
            else:
                external = b'first\r\nlast\x1aOTHER' if mode == 29 else b'other'
                assert target.read_bytes() == external.ljust(128, b'\x1a'), mode
            copies = [f for f in drive.iterdir() if f.suffix.upper() == '.TMP']
            assert len(copies) == 1, (mode, copies)
            expected = b'!\r\n' if mode == 26 else b'!first\r\nlast\r\n'
            assert copies[0].read_bytes().split(b'\x1a', 1)[0] == expected
        elif mode in (0, 24, 28, 30, 31):
            if mode == 30:
                target = drive / "FS0000.TMP"
                assert [f.name.upper() for f in drive.iterdir()] == ["FS0000.TMP"]
            expected = {31: b'first\r\nlast\r\n', 0: b'saved\r\nlast\r\n', 28: b'12\r\n', 30: b'12\r\n',
                        24: b'\t!XYZ\r\n'+b'Q'*100+b'!follow\r\nkeep\r\n'}[mode]
            assert target.read_bytes().split(b'\x1a', 1)[0] == expected
        else:
            assert target.read_bytes() == original, mode
        assert (wd / 'EDIT.TXT').read_bytes() == b'DEFAULT DRIVE'

# Exercise the real startup path: a failed load must exit before editing.
for original in (b'X'*33000+b'\r\n', b'first\r\npre\0KEEP\x1a', b'\0KEEP', b'\t'*4096+b'\x1a'):
    with tempfile.TemporaryDirectory() as folder:
        wd = Path(folder)
        (wd / 'INPUT.C').write_bytes(original)
        p = subprocess.run(['emu2', str(root / 'kilo.cmd'), 'INPUT.C'], cwd=wd,
                           stdin=subprocess.DEVNULL, capture_output=True,
                           start_new_session=True, timeout=10)
        assert b'Cannot load complete file' in p.stdout+p.stderr
        assert (wd / 'INPUT.C').read_bytes() == original
print("Kilo: file, allocation-failure, editing, search, viewport and conflict checks passed")
