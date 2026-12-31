#!/usr/bin/env python3
"""Reject Aztec overlays that contain uninitialized static data.

The Aztec overlay entry code clears that data through ES, which CP/M leaves
pointing at its own segment after the overlay is read. The clear then lands in
the operating system. Initialize every static variable of an overlay instead.
"""
from pathlib import Path
import struct
import sys

failed = False
for name in sys.argv[1:]:
    # magic, code start, code size, data start, data size, BSS size, entry
    header = struct.unpack("<7H", Path(name).read_bytes()[:14])
    assert header[0] == 0xF2, f"{name}: not an Aztec overlay"
    if header[5]:
        print(f"{name}: {header[5]} bytes of uninitialized static data")
        failed = True
if failed or len(sys.argv) == 1:
    sys.exit(1)
print(f"{len(sys.argv) - 1} overlays contain no uninitialized static data")
