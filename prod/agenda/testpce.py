"""Run AGENDA on private copies of the ports reference disks."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from pceguest import Guest

SYSTEMS = [('cpm86', 'cpm86-1.1'), ('ccpm86', 'ccpm86-3.1'),
           ('cdos32', 'cdos-3.2'), ('cdos41', 'cdos-4.1'), ('cdos62', 'cdos-6.2')]
PROMPT = r'^\s*0?A[:\\]*>\s*$'


def run(*command):
    subprocess.run(command, cwd=ROOT, timeout=30, check=True)


def check(profile, boot, work):
    shutil.copytree(ROOT / 'rom', work / 'rom')
    shutil.copyfile(ROOT / 'ref' / (boot + '.img'), work / 'boot.img')
    disk = work / 'data.img'
    programs = [HERE / 'agenda.cmd', HERE / 'demo.agd']
    if profile == 'cdos62':
        run('mformat', '-C', '-i', disk, '-f', '360', '::')
        run('mcopy', '-i', disk, *programs, '::')
    else:
        raw = work / 'logical.img'
        run(sys.executable, 'tools/pack_floppy_320.py', raw, '--format', 'cpm86-320',
            '--boot', 'ref/bootsect.bin', '--loader', 'ref/loader.bin')
        run('cpmcp', '-f', 'cpm86-320', raw, *programs, '0:')
        run(sys.executable, 'tools/pack_floppy_order.py', 'twist', raw, disk)
    cfg = (ROOT / (profile + '.cfg')).read_text().split('disk {')[0]
    (work / 'test.cfg').write_text(cfg.replace('sdl:lowpass=5000', 'null') +
        'disk { drive=0 type="auto" file="boot.img" }\n'
        'disk { drive=1 type="auto" file="data.img" }\n')
    guest = Guest(work)
    try:
        guest.until(PROMPT)
        guest.type('b:\n')
        prompt = PROMPT.replace('A', 'B')
        guest.until(prompt)
        guest.type('agenda demo.agd\n')
        guest.until(r'Wednesday  1984-02-29[\s\S]*Ready')
        guest.monitor('key pagedown')
        guest.until('Thursday  1984-03-29')
        guest.monitor('key pageup')
        guest.until('Wednesday  1984-02-29')
        guest.monitor('key home')
        guest.until('Wednesday  1984-02-01')
        guest.monitor('key end')
        guest.until('Wednesday  1984-02-29')
        guest.monitor('key right')
        guest.until(r'Thursday  1984-03-01[\s\S]*Engineering meeting')
        guest.monitor('key left')
        guest.until('Wednesday  1984-02-29')
        guest.monitor('key return')
        guest.until(r'\[D Day\][\s\S]*1 of 9')
        guest.monitor('key down')
        guest.until('2 of 9')
        guest.monitor('key up')
        guest.until('1 of 9')
        guest.type('v')
        guest.until(r'\[V Tasks\][\s\S]*1 of 5')
        guest.type(' ')
        guest.until(r'\[X\] P1  Confirm tracking stations')
        guest.type('w')
        guest.until('Save .AGD')
        guest.type('copy.agd\n')
        guest.until('Saved')
        guest.type('q')
        guest.until(prompt)
        guest.type('agenda copy.agd\n')
        guest.until(r'\[X\] P1  Confirm tracking stations[\s\S]*Ready')
        # Replace the reopened file on the guest filesystem. Check both the
        # first edit and the new record after a second cold application start.
        guest.type('n')
        guest.until(r'^Note:$')
        guest.type('second save\n')
        guest.until(r'second save[\s\S]*Ready')
        guest.type('s')
        guest.until('Saved')
        guest.type('q')
        guest.until(prompt)
        guest.type('agenda copy.agd\n')
        guest.until(r'second save[\s\S]*\[X\] P1  Confirm tracking stations[\s\S]*Ready')
        guest.type('q')
        guest.until(prompt)
        print('PASS', boot, flush=True)
    finally:
        guest.close()


if __name__ == '__main__':
    for profile, boot in SYSTEMS:
        with tempfile.TemporaryDirectory() as folder:
            check(profile, boot, Path(folder))
