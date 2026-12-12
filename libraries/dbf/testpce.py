"""Verify guest DBF writes after dismounting a disposable PCE disk."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from test import PAD_NAMES, verify, write_inputs

PROJECT = Path(__file__).resolve().parent
ROOT = PROJECT.parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from pceguest import Guest

SYSTEMS = [('cpm86', 'cpm86-1.1'), ('ccpm86', 'ccpm86-3.1'),
           ('cdos32', 'cdos-3.2'), ('cdos41', 'cdos-4.1'), ('cdos62', 'cdos-6.2')]


def run(*cmd):
    subprocess.run(cmd, cwd=ROOT, check=True)


def check(profile, boot, wd):
    shutil.copytree(ROOT / 'rom', wd / 'rom')
    shutil.copyfile(boot, wd / 'boot.img')
    write_inputs(wd)
    inputs = [wd / name for name in ('input.dbf', *PAD_NAMES)]
    raw, disk = wd / 'logical.img', wd / 'data.img'
    fat = profile == 'cdos62'
    if fat:
        run('mformat', '-C', '-i', disk, '-f', '360', '::')
        run('mcopy', '-i', disk, PROJECT / 'dbftest.cmd', *inputs, '::')
    else:
        run(sys.executable, 'tools/pack_floppy_320.py', raw, '--format', 'cpm86-320',
            '--boot', 'ref/bootsect.bin', '--loader', 'ref/loader.bin')
        run('cpmcp', '-f', 'cpm86-320', raw, PROJECT / 'dbftest.cmd', *inputs, '0:')
        run(sys.executable, 'tools/pack_floppy_order.py', 'twist', raw, disk)
    for src in inputs:
        src.unlink()
    config = (ROOT / (profile + '.cfg')).read_text().split('disk {', 1)[0]
    (wd / 'test.cfg').write_text(config.replace('sdl:lowpass=5000', 'null') +
        'disk { drive=0 type="auto" file="boot.img" }\n'
        'disk { drive=1 type="auto" file="data.img" }\n')
    guest = Guest(wd)
    try:
        guest.until(r'^\s*0?A[:\\]*>\s*$')
        guest.type('b:\n')
        guest.until(r'^\s*0?B[:\\]*>\s*$')
        guest.type('dbftest\n')
        screen = guest.until(r'DBF (tests passed|failure)')
        assert 'DBF tests passed' in screen, screen
        guest.until(r'^\s*0?B[:\\]*>\s*$')
        guest.eject(1)
    finally:
        guest.close()
    if not fat:
        run(sys.executable, 'tools/pack_floppy_order.py', 'untwist', disk, raw)
    for name in ('input.dbf', 'new.dbf', *PAD_NAMES):
        if fat:
            run('mcopy', '-i', disk, '::' + name, wd / name)
        else:
            run('cpmcp', '-f', 'cpm86-320', raw, '0:' + name, wd / name)
    verify(wd)
    print('PASS', boot.stem, flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--dosplus', type=Path)
    args = parser.parse_args()
    systems = [(profile, ROOT / 'ref' / (name + '.img')) for profile, name in SYSTEMS]
    if args.dosplus:
        systems.append(('cpm86', args.dosplus))
    for profile, boot in systems:
        with tempfile.TemporaryDirectory() as folder:
            check(profile, boot, Path(folder))
