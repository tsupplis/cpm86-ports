"""Run CONFVIEW on private copies of the ports reference disks."""
import argparse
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


def check(profile, boot, adapter, work, cpu="8088"):
    shutil.copytree(ROOT / 'rom', work / 'rom')
    shutil.copyfile(ROOT / 'ref' / (boot + '.img'), work / 'boot.img')
    disk = work / 'data.img'
    programs = [HERE / 'confview.cmd']
    if profile == 'cdos41' and cpu == '8088':
        # Clamp the DATA group's maximum to its minimum on a private copy.
        # The next command's budget must be independent of our allocation.
        small = work / 'small.cmd'
        header = bytearray(programs[0].read_bytes())
        assert header[9] == 2 and header[14:16] != header[16:18]
        header[16:18] = header[14:16]
        small.write_bytes(header)
        programs.append(small)
    if profile == 'cdos62':
        run('mformat', '-C', '-i', disk, '-f', '360', '::')
        run('mcopy', '-i', disk, HERE / 'confview.cmd', '::')
    else:
        raw = work / 'logical.img'
        run(sys.executable, 'tools/pack_floppy_320.py', raw, '--format', 'cpm86-320',
            '--boot', 'ref/bootsect.bin', '--loader', 'ref/loader.bin')
        run('cpmcp', '-f', 'cpm86-320', raw, *programs, '0:')
        run(sys.executable, 'tools/pack_floppy_order.py', 'twist', raw, disk)
    cfg = (ROOT / (profile + '.cfg')).read_text().split('disk {')[0]
    cfg = cfg.replace('model = "8088"', f'model = "{cpu}"')
    (work / 'test.cfg').write_text(cfg.replace('sdl:lowpass=5000', 'null') +
        'disk { drive=0 type="auto" file="boot.img" }\n'
        'disk { drive=1 type="auto" file="data.img" }\n')
    guest = Guest(work, adapter)
    try:
        banner = guest.until(PROMPT)
        if cpu in ('v20', 'v30'):
            assert '8080 Emulation : V20/V30' in banner, banner
        guest.type('b:confview\n')
        screen = guest.until(r'Operating System:[\s\S]*Serial Port\(s\):[\s\S]*' + PROMPT)
        report = screen[screen.index('Operating System:'):]
        verify_report(profile, adapter, cfg, report, cpu)
        if len(programs) > 1:
            guest.type('b:small\n')
            # Require a fresh command echo and a return to the shell.
            screen = guest.until(r'(?i)b:small[\s\S]*Operating System:[\s\S]*' + PROMPT)
            second = screen[screen.rindex('Operating System:'):]
            verify_report(profile, adapter, cfg, second, cpu)
        print('PASS', boot, cpu, adapter, flush=True)
    finally:
        guest.close()


def verify_report(profile, adapter, cfg, report, cpu):
    # Check against the emulated machine settings independently of BDOS.
    names = {'cpm86': ('CP/M-86 1.1', '2.2'),
             'ccpm86': ('Concurrent CP/M-86 3.1', '3.1'),
             'cdos32': ('Concurrent DOS 3.2', '3.2'),
             'cdos41': ('Concurrent DOS 4.1', '4.1'),
             'cdos62': ('Concurrent DOS XM 6.2', '6.2')}
    name, version = names[profile]
    processor = '8086/8088'
    if cpu in ('v20', 'v30'):
        processor = 'NEC V20/V30'
        name = name.replace('CP/M-86', 'CP/M-816').replace('DOS 4.1', 'DOS (816) 4.1')
    ram = re.search(r'ram\s*\{[^}]*size\s*=\s*(\d+)K', cfg)[1]
    drives = re.search(r'floppy_disk_drives\s*=\s*(\d+)', cfg)[1]
    for field in ('Operating System: ' + name, 'BDOS Version: ' + version,
                  'ROM BIOS: IBM', 'BIOS Date: 11/08/82', processor + ' XT Machine',
                  'Base Memory: ' + ram + 'K', 'Floppy Drive(s): ' + drives,
                  'Current Drive: A:', 'User Area: 0', 'Logged Drives: A: B:',
                  'LPT1=378h', 'COM1=3F8h'):
        assert field in report, (profile, field, report)
    # Whole KiB from the reference kernels' free regions plus the private
    # loader allocation. XM has less free RAM than its configured ceiling.
    free, limit = {'cpm86': (485, None), 'ccpm86': (472, 256),
                   'cdos32': (353, 256), 'cdos41': (437, 256),
                   'cdos62': (291, 640)}[profile]
    assert f'Free Memory: {free}K' in report, report
    assert f'Usable: {min(free, limit or free)}K' in report, report
    if limit:
        assert f'Process Limit: {limit}K' in report, report
    else:
        assert 'Process Limit:' not in report, report
    assert 'Largest Now:' not in report, report
    if profile in ('ccpm86', 'cdos32', 'cdos41'):
        assert 'Command Processor: PCTmp0' in report and 'Personality: PC-MODE' in report, report
    else:
        assert 'Command Processor:' not in report, report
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
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--nec', action='store_true', help='also test 816 on V20 and V30')
    args = parser.parse_args()
    for profile, boot in SYSTEMS:
        adapters = ('vga', 'ega', 'cga') if profile in ('cpm86', 'ccpm86') else ('vga',)
        for adapter in adapters:
            with tempfile.TemporaryDirectory() as folder:
                check(profile, boot, adapter, Path(folder))
        if args.nec and profile in ('cpm86', 'ccpm86', 'cdos41'):
            for cpu in ('v20', 'v30'):
                with tempfile.TemporaryDirectory() as folder:
                    check(profile, boot, 'vga', Path(folder), cpu)
