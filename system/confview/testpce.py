"""Run CONFVIEW on private copies of the ports reference disks."""
from pathlib import Path
import re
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


def check(profile, boot, adapter, work):
    shutil.copytree(ROOT / 'rom', work / 'rom')
    shutil.copyfile(ROOT / 'ref' / (boot + '.img'), work / 'boot.img')
    disk = work / 'data.img'
    if profile == 'cdos62':
        run('mformat', '-C', '-i', disk, '-f', '360', '::')
        run('mcopy', '-i', disk, HERE / 'confview.cmd', '::')
    else:
        raw = work / 'logical.img'
        run(sys.executable, 'tools/pack_floppy_320.py', raw, '--format', 'cpm86-320',
            '--boot', 'ref/bootsect.bin', '--loader', 'ref/loader.bin')
        run('cpmcp', '-f', 'cpm86-320', raw, HERE / 'confview.cmd', '0:')
        run(sys.executable, 'tools/pack_floppy_order.py', 'twist', raw, disk)
    cfg = (ROOT / (profile + '.cfg')).read_text().split('disk {')[0]
    (work / 'test.cfg').write_text(cfg.replace('sdl:lowpass=5000', 'null') +
        'disk { drive=0 type="auto" file="boot.img" }\n'
        'disk { drive=1 type="auto" file="data.img" }\n')
    guest = Guest(work, adapter)
    try:
        guest.until(PROMPT)
        guest.type('b:confview\n')
        screen = guest.until(r'Operating System:[\s\S]*Serial Port\(s\):[\s\S]*' + PROMPT)
        report = screen[screen.index('Operating System:'):]
        verify_report(profile, adapter, cfg, report)
        print('PASS', boot, adapter, flush=True)
    finally:
        guest.close()


def verify_report(profile, adapter, cfg, report):
    # Check against the emulated machine settings independently of BDOS.
    names = {'cpm86': ('CP/M-86 1.1', '2.2'),
             'ccpm86': ('Concurrent CP/M-86 3.1', '3.1'),
             'cdos32': ('Concurrent DOS 3.2', '3.2'),
             'cdos41': ('Concurrent DOS 4.1', '4.1'),
             'cdos62': ('Concurrent DOS XM 6.2', '6.2')}
    name, version = names[profile]
    ram = re.search(r'ram\s*\{[^}]*size\s*=\s*(\d+)K', cfg)[1]
    drives = re.search(r'floppy_disk_drives\s*=\s*(\d+)', cfg)[1]
    for field in ('Operating System: ' + name, 'BDOS Version: ' + version,
                  'ROM BIOS: IBM', 'BIOS Date: 11/08/82', '8086/8088 XT Machine',
                  'Base Memory: ' + ram + 'K', 'Floppy Drive(s): ' + drives,
                  'Current Drive: A:', 'User Area: 0', 'Logged Drives: A: B:',
                  'LPT1=378h', 'COM1=3F8h'):
        assert field in report, (profile, field, report)
    free = re.search(r'Largest Free: (\d+)K', report)
    assert free and 0 < int(free[1]) < int(ram), report
    if profile != 'cpm86':
        for field in ('Video Address', 'Video RAM Size', 'EGA Switches',
                      'Extended Memory', 'Clock/Calendar', 'Hard Drive(s)'):
            assert field not in report, (profile, report)
    if profile in ('cdos32', 'cdos62'):
        assert 'Video Adapter' not in report, report
    elif adapter in ('vga', 'ega'):
        assert 'Video Adapter: ' + adapter.upper() in report, report
    elif profile == 'cpm86':
        assert 'Video Adapter: CGA compatible' in report, report
    else:
        assert 'Video Adapter' not in report, report


if __name__ == '__main__':
    for profile, boot in SYSTEMS:
        adapters = ('vga', 'ega', 'cga') if profile in ('cpm86', 'ccpm86') else ('vga',)
        for adapter in adapters:
            with tempfile.TemporaryDirectory() as folder:
                check(profile, boot, adapter, Path(folder))
