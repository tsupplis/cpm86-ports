#!/usr/bin/env python3
"""Check SETBOOT's COM payload, its CP/M-86 CMD wrapper and its safe exits."""
import os
from pathlib import Path
import subprocess

PORT = Path(__file__).resolve().parents[2] / 'system/setboot'
com = (PORT / 'setboot.com').read_bytes()
cmd = (PORT / 'setboot.cmd').read_bytes()

assert cmd[0] == 1 and cmd[9] == 0, 'unexpected CMD group descriptors'
assert cmd[128:384] == bytes(256), 'unexpected base page contents'
assert cmd[384:384 + len(com)] == com, 'CMD payload differs from COM'
assert not any(cmd[384 + len(com):]), 'nonzero CMD padding'
print('SETBOOT: CMD header, base page, COM payload and padding passed')


def run(program, version, *arguments):
    """Return the text printed under emu2; a hang raises TimeoutExpired."""
    result = subprocess.run(['emu2', str(PORT / program), *arguments],
                            env=dict(os.environ, EMU2_CPM_VER=version),
                            stdin=subprocess.DEVNULL, capture_output=True, timeout=5)
    return (result.stdout + result.stderr).decode('latin-1')


for version in '1.1', '3.1', '4.1', '5.0', '6.2':
    output = run('setboot.cmd', version)
    assert 'SETBOOT needs CP/M-86 1.1, CCP/M-86 3.1 or DOS.' in output, (version, output)
    assert 'Slot' not in output and 'MBR' not in output, (version, output)
    print('PASS unsupported BDOS', version)

for program, usage in ('setboot.cmd', '[WB] or [CB]'), ('setboot.com', '[/WB | /CB]'):
    for arguments in ['5'], ['129:'], ['1', '2'], ['/WB'], ['2x']:
        output = run(program, '2.2', *arguments)
        assert 'Invalid parameters.' in output and usage in output, (program, arguments, output)
    print('PASS argument errors', program)
