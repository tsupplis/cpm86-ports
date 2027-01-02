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


PAD_NAMES = ('pad0.dbf', 'pad1.dbf', 'pad2.dbf')


def padding_table(index, appended=False):
    width = 60 + index
    header = bytearray(64)
    struct.pack_into('<BBBBIHH', header, 0, 3, 126, 12, 12,
                     2 if appended else 1, 65, width + 1)
    header[32:36] = b'TEXT'
    header[43], header[48] = ord('C'), width
    data = header + b'\r ' + b'A\x1aB'.ljust(width)
    if appended:
        data.extend(b' ' + b'NEXT'.ljust(width))
    return data + b'\x1a'


def write_inputs(work):
    (work / 'input.dbf').write_bytes(fixture())
    for i, name in enumerate(PAD_NAMES):
        data = padding_table(i)
        assert len(data) == 127 + i
        (work / name).write_bytes(data + b'\xe5' * (-len(data) % 128))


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
    outputs = [('input.dbf', expected), ('new.dbf', new)]
    outputs.extend((name, padding_table(i, True)) for i, name in enumerate(PAD_NAMES))
    for name, wanted in outputs:
        actual = (work / name).read_bytes()
        assert actual[:len(wanted)] == wanted, name
        assert len(actual) <= (len(wanted) + 127) // 128 * 128, name


if __name__ == '__main__':
    root = Path(__file__).resolve().parent
    for ext in ('cmd', 'com'):
        with tempfile.TemporaryDirectory() as folder:
            wd = Path(folder)
            write_inputs(wd)
            program = shutil.copy(root / ('dbftest.' + ext), wd)
            result = subprocess.run(['emu2', program], cwd=wd, capture_output=True,
                                    timeout=30, check=True)
            assert b'DBF tests passed' in result.stdout, result.stdout
            verify(wd)
            # Change one independent header property per malformed table.
            demo = shutil.copy(root / ('dbfdemo.' + ext), wd)
            padded = fixture()
            padded[42] = ord('X')  # NAME ends at byte 36.
            (wd / 'padded.dbf').write_bytes(padded)
            result = subprocess.run(['emu2', demo, 'padded.dbf'], cwd=wd,
                                    capture_output=True, timeout=30, check=True)
            assert b'NAME C 100 0' in result.stdout, result.stdout
            for offset, value, code in [(0, b'\x83', -3), (14, b'\1', -3),
                                        (15, b'\1', -3), (28, b'\1', -3),
                                        (32, b'ABCDEFGHIJK', -4),
                                        (43, b'M', -3), (8, b'\x20\x00', -2),
                                        (10, b'\xff\xff', -2), (160, b'X', -2),
                                        (4, b'\xff\xff\xff\x7f', -2),
                                        # 67,700 records end past 8 MB.
                                        (4, struct.pack('<I', 67700), -2)]:
                bad = fixture()
                bad[offset:offset + len(value)] = value
                (wd / 'bad.dbf').write_bytes(bad)
                result = subprocess.run(['emu2', demo, 'bad.dbf'], cwd=wd,
                                        capture_output=True, timeout=30)
                assert ('Open error %d' % code).encode() in result.stdout, result.stdout
            print('PASS', ext, 'create, update beyond 64 KiB, append, delete and recall')
