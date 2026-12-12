"""Cross the 64 KiB boundary and compare the entire logical DBF byte stream."""
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

FIELDS = [('NAME', 'C', 100, 0), ('AMOUNT', 'N', 14, 4),
          ('DAY', 'D', 8, 0), ('ACTIVE', 'L', 1, 0)]
WIDTH = 124
HEADER = 161


def fixture():
    header = bytearray(32)
    struct.pack_into('<BBBBIHH', header, 0, 3, 126, 12, 12, 600, HEADER, WIDTH)
    for name, kind, width, decimals in FIELDS:
        descriptor = bytearray(32)
        descriptor[:len(name)] = name.encode()
        descriptor[11] = ord(kind)
        descriptor[16:18] = bytes([width, decimals])
        header.extend(descriptor)
    rows = [b' ' + ('ROW%d' % i).encode().ljust(100) + b'        1.2300'
            + b'20260131T' for i in range(600)]
    return header + b'\r' + b''.join(rows) + b'\x1a'


def verify(work):
    expected = fixture()
    struct.pack_into('<I', expected, 4, 601)
    start = HEADER + 550 * WIDTH + 101
    expected[start:start + 14] = b'-12345678.9012'
    expected[-1:] = b'*' + b'APPENDED'.ljust(100) + b' ' * 22 + b'F\x1a'
    new = bytearray(expected[:HEADER])
    new[1:4] = bytes(3)
    struct.pack_into('<I', new, 4, 1)
    new.extend(b' ' + b'NEW'.ljust(100) + b' ' * 14 + b'20261212 \x1a')
    for name, wanted in [('input.dbf', expected), ('new.dbf', new)]:
        actual = (work / name).read_bytes()
        assert actual[:len(wanted)] == wanted, name
        assert len(actual) <= (len(wanted) + 127) // 128 * 128, name


if __name__ == '__main__':
    root = Path(__file__).resolve().parent
    for ext in ('cmd', 'com'):
        with tempfile.TemporaryDirectory() as folder:
            wd = Path(folder)
            (wd / 'input.dbf').write_bytes(fixture())
            program = shutil.copy(root / ('dbftest.' + ext), wd)
            result = subprocess.run(['emu2', program], cwd=wd, capture_output=True,
                                    timeout=30, check=True)
            assert b'DBF tests passed' in result.stdout, result.stdout
            verify(wd)
            # Change one independent header property per malformed table.
            demo = shutil.copy(root / ('dbfdemo.' + ext), wd)
            for offset, value, code in [(0, b'\x83', -3), (28, b'\1', -3),
                                        (43, b'M', -3), (8, b'\x20\x00', -2),
                                        (10, b'\xff\xff', -2), (160, b'X', -2),
                                        (4, b'\xff\xff\xff\x7f', -2)]:
                bad = fixture()
                bad[offset:offset + len(value)] = value
                (wd / 'bad.dbf').write_bytes(bad)
                result = subprocess.run(['emu2', demo, 'bad.dbf'], cwd=wd,
                                        capture_output=True, timeout=30)
                assert ('Open error %d' % code).encode() in result.stdout, result.stdout
            print('PASS', ext, 'create, update beyond 64 KiB, append, delete and recall')
