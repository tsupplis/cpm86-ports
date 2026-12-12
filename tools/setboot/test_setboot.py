#!/usr/bin/env python3
"""Check SETBOOT's COM payload and its CP/M-86 CMD wrapper."""
from pathlib import Path

PORT = Path(__file__).resolve().parents[2] / 'system/setboot'
com = (PORT / 'setboot.com').read_bytes()
cmd = (PORT / 'setboot.cmd').read_bytes()

assert cmd[0] == 1 and cmd[9] == 0, 'unexpected CMD group descriptors'
assert cmd[128:384] == bytes(256), 'unexpected base page contents'
assert cmd[384:384 + len(com)] == com, 'CMD payload differs from COM'
assert not any(cmd[384 + len(com):]), 'nonzero CMD padding'
print('SETBOOT: CMD header, base page, COM payload and padding passed')
