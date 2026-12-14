"""Prefix the template with LTPL and its exact unsigned 16-bit byte count."""
from pathlib import Path
import struct
import sys


def pack(source, destination):
    notice = Path("LICENSE.md").read_bytes().split(b"##")[0].strip()
    data = b"/*\n" + notice + b"\n*/\n" + Path(source).read_bytes()
    data = data.replace(b"\n", b"\r\n")
    if not 0 < len(data) <= 65529:
        raise ValueError('template must contain 1..65529 bytes')
    Path(destination).write_bytes(b'LTPL' + struct.pack('<H', len(data)) + data)


if __name__ == '__main__':
    pack(*sys.argv[1:])
