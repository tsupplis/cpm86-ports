"""Check the plain report on emu2. Real Concurrent kernels use testpce.py."""
import os
from pathlib import Path
import re
import subprocess
import tempfile

PROGRAM = Path(__file__).resolve().with_name('confview.cmd')
with tempfile.TemporaryDirectory() as folder:
    for version in ('3.1', '4.1', '6.2'):
        proc = subprocess.run(['emu2', PROGRAM], cwd=folder, capture_output=True,
                              env=dict(os.environ, EMU2_CPM_VER=version),
                              timeout=10, check=True)
        report = proc.stdout.decode('ascii')
        assert 'BDOS Version: ' + version in report, report
        assert 'User Area: 0' in report, report
        assert re.search(r'Largest Free: \d+K', report), report
        assert re.search(r'Current Drive: ([A-P]):.*\n\s*Logged Drives: \1:', report), report
        assert 'Video Address' not in report and 'Clock/Calendar' not in report, report
        for line in report.splitlines():
            assert len(line) < 80 and '\x1b' not in line, line
            if line.strip():
                assert line[18:20] == ': ' and line[20:].strip(), line
        assert not list(Path(folder).iterdir())
        print('PASS emu2 BDOS', version)
