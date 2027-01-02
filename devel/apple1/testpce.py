"""Check APPLE1.CMD in PCE on CP/M-86 and Concurrent CP/M-86."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from pceguest import Guest

FILES = ('apple1.cmd', 'samples/hello.woz', 'samples/guess.bas')


def run(*args):
    subprocess.run(args, cwd=ROOT, timeout=30, check=True)


def make_disk(work, files):
    logical = work / 'logical.img'
    run(sys.executable, 'tools/pack_floppy_320.py', logical, '--format', 'cpm86-320',
        '--boot', 'ref/bootsect.bin', '--loader', 'ref/loader.bin')
    run('cpmcp', '-f', 'cpm86-320', logical, *files, '0:')
    run(sys.executable, 'tools/pack_floppy_order.py', 'twist', logical, work / 'apple1.img')


def prepare(work, system, image):
    shutil.copytree(ROOT / 'rom', work / 'rom')
    shutil.copyfile(ROOT / 'ref' / image, work / 'boot.img')
    config = (ROOT / (system + '.cfg')).read_text().split('disk {')[0]
    (work / 'test.cfg').write_text(config.replace('sdl:lowpass=5000', 'null') +
        'disk { drive=0 type="auto" file="boot.img" }\n'
        'disk { drive=1 type="auto" file="apple1.img" }\n')


def boot(guest):
    guest.until(r'^\s*0?A>\s*$')
    guest.type('b:\n')
    guest.until(r'^\s*0?B>\s*$')


def leave(guest):
    guest.monitor('key +ctrl x -ctrl')
    guest.until(r'^\s*0?B>\s*$')


def check(system, image):
    with tempfile.TemporaryDirectory(prefix='apple1-pce-') as directory:
        work = Path(directory)
        make_disk(work, [HERE / name for name in FILES])
        prepare(work, system, image)
        guest = Guest(work)
        try:
            boot(guest)
            guest.type('apple1 hello.woz\n')
            guest.until(r'^ {20}0280: A2HELLO, WORLD!')
            for i, key in enumerate('ff00.ff07', 1):
                guest.type(key)
                guest.until(r'^ {20}' + 'FF00\\.FF07'[:i + (i > 4)] + '$')
            guest.type('\n')
            guest.until(r'^ {20}FF00: D8 58 A0 7F 8C 12 D0 A9')
            leave(guest)
            guest.type('apple1 guess.bas\n')
            guest.until(r'^ {20}GUESS MY NUMBER, 1 TO 100\n {20}\?$')
            guest.type('0')
            guest.until(r'^ {20}\?0$')
            guest.type('\n')
            guest.until(r'^ {20}TOO LOW\n {20}\?$')
            leave(guest)
        finally:
            guest.close()
    return system + ': machine code, typed commands, BASIC and exit'


if __name__ == '__main__':
    with ThreadPoolExecutor() as pool:
        for result in [pool.submit(check, *system) for system in
                       (('cpm86', 'cpm86-1.1.img'), ('ccpm86', 'ccpm86-3.1.img'))]:
            print('PASS', result.result(), flush=True)
