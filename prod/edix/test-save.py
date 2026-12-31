"""Validate replacement and rollback on separate guest drives."""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parent


def check(build, mode):
    with tempfile.TemporaryDirectory() as folder:
        wd = Path(folder)
        drive = wd / 'b'
        drive.mkdir()
        (wd / 'BASE.DAT').write_bytes(b'DEFAULT DRIVE')
        (drive / 'BASE.DAT').write_bytes(b'OLD')
        (drive / 'FS0000.TMP').write_bytes(b'OCCUPIED')
        env = dict(os.environ, EMU2_DRIVE_B=str(drive))
        if build == 'com':
            env['EMU2_DOSVER'] = '1.10'
        p = subprocess.run(['emu2', str(root / f'tests/work/testsave.{build}'), str(mode)],
                           cwd=wd, env=env, stdin=subprocess.DEVNULL,
                           capture_output=True, start_new_session='CPM86_TEST_CONSOLE' not in os.environ, timeout=10)
        text = (p.stdout+p.stderr).decode('latin1')
        assert p.returncode == 0 and 'SAVE PASS' in text and 'FAIL:' not in text, text
        assert (wd / 'BASE.DAT').read_bytes() == b'DEFAULT DRIVE'
        assert (drive / 'FS0000.TMP').read_bytes() == b'OCCUPIED'
        contents = [f.read_bytes().rstrip(b'\0\x1a') for f in drive.iterdir()]
        if mode == 4:
            assert (drive / 'BASE.DAT').read_bytes() == b'OLD'
            assert len(contents) == 2, contents
            return
        if mode:
            assert b'OLD' in contents, (mode, contents)
        if mode == 3:
            assert not (drive / 'BASE.DAT').exists()
            assert sorted(contents) == [b'NEW', b'OCCUPIED', b'OLD'], contents
        assert b'NEW' in contents, (mode, contents)


for build, count in (('cmd', 4), ('com', 5)):
    for mode in range(count):
        check(build, mode)
    print(f'{count} replacement and recovery cases passed (.{build})')
