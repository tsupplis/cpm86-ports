"""Run the API checks under emu2, where drive B receives their files, and check
that a small program links only the library code it uses."""
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as folder:
    done = subprocess.run(['emu2', str(ROOT / 'apitest.cmd')], cwd=folder,
                          env=dict(os.environ, EMU2_DRIVE_B=folder),
                          stdin=subprocess.DEVNULL, capture_output=True, timeout=20)
text = (done.stdout + done.stderr).decode('latin1')
assert 'PDCurses API passed' in text, text[-500:]
repaint = text.split('REPAINT')[1]
assert 'two words' in repaint and '#' in repaint and len(repaint) < 100, (len(repaint), repaint)
print('PASS curses API: startup, windows, pads, formatting, strings, soft labels, '
      'repaint, reserved lines and timing')

# A static name is private to its link unit. Another unit that used it would
# only fail in the first program that links that unit.
for source in sorted([*ROOT.glob('pdcurses/*.c'), *ROOT.glob('cpm86/*.c')]):
    code = re.sub(r'/\*(?! link unit).*?\*/|"(\\.|[^"\\])*"', '', source.read_text(), flags=re.S)
    units = code.split('/* link unit */')[1:]
    for unit in units:
        for name in re.findall(r'^static [\w \t*]*?\*?(\w+)\s*[\[(=;]', unit, re.M):
            assert sum(bool(re.search(r'\b%s\b' % name, other)) for other in units) == 1, (source.name, name)
print('PASS curses link units: no static is shared')

# The first CMD group descriptor gives the code length in 16-byte paragraphs.
CODE_LIMIT = 20000
header = (ROOT / 'minimal.cmd').read_bytes()[:3]
code = int.from_bytes(header[1:3], 'little') * 16
assert header[0] == 1 and code < CODE_LIMIT, (header[0], code)
print('PASS curses size: %d bytes of code in a minimal program' % code)
