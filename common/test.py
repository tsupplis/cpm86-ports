"""Compare crc32_add with the published check value and Python's zlib."""
from pathlib import Path
import subprocess
import zlib

PROGRAM = Path(__file__).resolve().with_name('crctest.cmd')
EVERY = zlib.crc32(bytes(range(256)))
expected = [0xcbf43926, EVERY, 0, EVERY]
result = subprocess.run(['emu2', str(PROGRAM)], stdin=subprocess.DEVNULL,
                        capture_output=True, timeout=10, check=True)
printed = [int(line, 16) for line in result.stdout.split()]
assert printed == expected, (printed, expected)
print('PASS crc32_add:', len(expected), 'checksums')
