"""Check crc32_add against Python's zlib, and the file name checks."""
from pathlib import Path
import os
import subprocess
import zlib

ROOT = Path(__file__).resolve().parent


def lines(program, *args):
    result = subprocess.run(['emu2', str(ROOT / program), *(arg.encode('latin1') for arg in args)],
                            env=dict(os.environ, EMU2_DEFAULT_DRIVE='A:'),
                            stdin=subprocess.DEVNULL, capture_output=True,
                            timeout=10, check=True)
    return result.stdout.decode('latin1').split()


EVERY = zlib.crc32(bytes(range(256)))
expected = [0xcbf43926, EVERY, 0, EVERY]
printed = [int(line, 16) for line in lines('crctest.cmd')]
assert printed == expected, (printed, expected)
print('PASS crc32_add:', len(expected), 'checksums')

# Typed name valid, stored name creatable here, same file as A:BASE.DAT,
# and the name without its prefix. The CCP folds the typed name to upper case.
NAMES = {
    'BASE.DAT': '111BASE.DAT', 'base.dat': '111BASE.DAT', 'A:BASE.DAT': '101BASE.DAT',
    'B:BASE.DAT': '100BASE.DAT', '0/A:BASE.DAT': '101BASE.DAT',
    '1/A:BASE.DAT': '100BASE.DAT', 'BASE.DA': '110BASE.DA',
    'LONGERNAME.TEXT': '010LONGERNAME.TEXT', '????????.???': '000????????.???',
    '*.DAT': '000*.DAT', 'Q:BASE.DAT': '000BASE.DAT', '../X': '000X',
    '.DAT': '000.DAT', 'A\\B': '000B', 'A\x01B': '000A\x01B',
    # CP/M ignores bit 7 in a name, so these are ?.DAT and BASE.DAT.
    '\xbf.DAT': '000\xbf.DAT', '\xc2ASE.DAT': '000\xc2ASE.DAT',
}
# One name a run: a CP/M command tail holds 127 characters.
printed = [line for name in NAMES for line in lines('nametest.cmd', name)]
assert printed == list(NAMES.values()), list(zip(NAMES, NAMES.values(), printed))
print('PASS file names:', len(NAMES), 'names')
