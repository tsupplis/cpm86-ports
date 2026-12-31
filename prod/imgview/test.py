"""Small deterministic PCX and BMP fixtures and native decoder checks."""
from pathlib import Path
import itertools
import random
import shutil
import struct
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
COLORS = [(0, 0, 0), (255, 0, 0), (0, 255, 0), (0, 0, 255),
          (255, 255, 0), (255, 0, 255), (0, 255, 255), (255, 255, 255)]


def encode(data):
    out = bytearray()
    for value, group in itertools.groupby(data):
        left = len(list(group))
        while left:
            n = min(left, 63)
            if n > 1 or value >= 192:
                out.append(192 + n)
            out.append(value)
            left -= n
    return out


def pcx(planar, rows):
    width, height = len(rows[0]), len(rows)
    stride = ((width + 7) // 8 if planar else width)
    stride += stride % 2
    data = bytearray(128)
    struct.pack_into('<4B4H', data, 0, 10, 5, 1, 1 if planar else 8,
                     7, 9, width + 6, height + 8)
    struct.pack_into('<BHH', data, 65, 4 if planar else 1, stride, 1)
    colors = b''.join(map(bytes, COLORS))
    data[16:64] = colors * 2
    for row in rows:
        if planar:
            packed = bytearray(4 * stride)
            for x, pixel in enumerate(row):
                for plane in range(4):
                    if pixel & (1 << plane):
                        packed[stride * plane + x // 8] |= 128 >> (x % 8)
            data.extend(encode(packed))
        else:
            data.extend(encode(bytes(row).ljust(stride, b'\x1a')))
    if not planar:
        data.extend(b'\x0c' + colors * 32)
    return bytes(data)


def bars(planar):
    # The high bit of the last plane and escaped high indices both matter.
    base = 8 if planar else 248
    return pcx(planar, [[base + x // 16 for x in range(128)]] * 48)


def bmp(bits, rows, bottom_up=True, count=0):
    """Build a Windows bitmap with nonzero padding and an offset gap."""
    width, height = len(rows[0]), len(rows)
    palette = b''.join(bytes((*COLORS[i % 8][::-1], 0))
                       for i in range(count or (1 << bits)))
    raster = bytearray()
    for row in reversed(rows) if bottom_up else rows:
        if bits == 4:
            for x in range(0, width, 2):
                low = row[x + 1] if x + 1 < width else 15
                raster.append(row[x] * 16 + low)
        else:
            raster.extend(row)
        raster.extend(b'\xaa' * (-len(raster) % 4))
    gap = bytes(6)
    offset = 54 + len(palette) + len(gap)
    header = struct.pack('<2sIHHI', b'BM', offset + len(raster), 0, 0, offset)
    dib = struct.pack('<IiiHHIIiiII', 40, width, height if bottom_up else -height,
                      1, bits, 0, len(raster), 0, 0, count, 0)
    return header + dib + palette + gap + raster


def check_bmp(work):
    for bits in (4, 8):
        for bottom_up in (False, True):
            count = 1 << bits
            rows = [bytes((x + y) % count for x in range(257)) for y in range(3)]
            (work / 'test.bmp').write_bytes(bmp(bits, rows, bottom_up))
            result = subprocess.run(['emu2', 'ivtest.cmd', 'A:TEST.BMP'], cwd=work,
                                    capture_output=True, timeout=10, check=True)
            lines = result.stdout.decode('ascii').lower().strip().splitlines()
            expected = [f'257 3 {count}']
            for y in reversed(range(3)) if bottom_up else range(3):
                expected.append((f'{y} ' if bottom_up else '') + rows[y].hex())
            assert lines == expected, str(lines)[:100]
    print('PASS 4/8-bit BMP rows, both orientations, odd widths and padding')


def check_large(work):
    """Rows and runs cross every reader's buffer at changing offsets."""
    noise = random.Random(4771)
    for planar, bits in ((True, 4), (False, 8)):
        rows = []
        for _ in range(40):
            row = []
            while len(row) < 403:
                row += [noise.randrange(1 << bits)] * noise.choice((1, 1, 2, 9, 70))
            rows.append(bytes(row[:403]))
        for name, data, bottom_up in (('big.pcx', pcx(planar, rows), False),
                                      ('big.bmp', bmp(bits, rows), True)):
            assert len(data) > 2048, len(data)
            (work / name).write_bytes(data)
            result = subprocess.run(['emu2', 'ivtest.cmd', 'A:' + name.upper()], cwd=work,
                                    capture_output=True, timeout=10, check=True)
            lines = result.stdout.decode('ascii').lower().strip().splitlines()
            expected = [f'403 40 {1 << bits}']
            for y in reversed(range(40)) if bottom_up else range(40):
                expected.append((f'{y} ' if bottom_up else '') + rows[y].hex())
            assert lines == expected, (name, bits)
    print('PASS 4/8-bit PCX and BMP files larger than the read buffers')


def check_bad_bmp(work):
    good = bmp(8, [bytes(257)] * 4)
    cases = [
        (2, 128, 'size'),
        (10, 52, 'offset'),
        (10, 0x80000000, 'offset'),
        (14, 12, 'header'),
        (18, 65537, 'exceeds'),
        (22, 0x80000000, 'exceeds'),
        (22, 0, 'bounds'),
        (26, 2, 'format'),
        (28, 24, 'format'),
        (30, 1, 'compression'),
        (46, 257, 'palette'),
    ]
    broken = []
    for field, value, message in cases:
        data = bytearray(good)
        struct.pack_into('<H' if field in (26, 28) else '<I', data, field, value)
        broken.append((data, message))
    broken.extend([(good[:256], 'Truncated BMP palette'),
                   (good[:-512], 'Truncated BMP raster'),
                   (bmp(4, [[0, 1, 2]], count=2), 'color index')])
    for data, message in broken:
        (work / 'bad.bmp').write_bytes(data)
        result = subprocess.run(['emu2', 'ivtest.cmd', 'A:BAD.BMP'], cwd=work,
                                capture_output=True, timeout=10)
        assert message.encode() in result.stdout, (message, result.stdout[-100:])
    print(f'PASS {len(broken)} malformed BMP cases')


def run():
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        shutil.copy(HERE / 'imgview.cmd', work)

        shutil.copy(HERE / 'ivtest.cmd', work)
        for planar in (True, False):
            count = 16 if planar else 256
            rows = [bytes(i % count for i in range(259)), bytes(259),
                    bytes([count - 1]) * 259]
            data = pcx(planar, rows)
            # Misleading palette markers in CP/M record padding must be ignored.
            (work / 'test.pcx').write_bytes(data + b'\x0c' * (-len(data) % 128))
            result = subprocess.run(['emu2', 'ivtest.cmd', 'A:TEST.PCX'], cwd=work,
                                    capture_output=True, timeout=10, check=True)
            lines = result.stdout.decode('ascii').lower().strip().splitlines()
            assert lines == [f'259 3 {count}'] + [row.hex() for row in rows], str(lines)[:100]
        print('PASS planar and indexed rows, RLE, padding and binary input')

        check_bmp(work)
        check_large(work)
        check_bad_bmp(work)

        def invoke(*args):
            p = subprocess.run(['emu2', 'imgview.cmd', *args], cwd=work,
                               capture_output=True, timeout=10)
            return p.stdout + p.stderr

        assert b'Usage' in invoke()
        assert b'Cannot open' in invoke('MISSING.PCX')
        good = bars(False)
        header = good[:128]
        for data, expected in [
            (bytes(128), b'Not a PCX'),
            (header[:2] + b'\0' + header[3:], b'Unsupported PCX encoding'),
            (header[:65] + b'\3' + header[66:], b'Unsupported PCX format'),
            (header[:8] + bytes(2) + header[10:], b'Invalid PCX bounds'),
            (header[:8] + b'\xff\xff' + header[10:], b'exceeds'),
            (header[:66] + b'\xff\xff' + header[68:], b'Invalid PCX stride'),
            (header, b'Truncated PCX raster'),
            (header + b'\xc0\xff', b'Invalid PCX run length'),
            (header + b'\xff\0' * 3, b'Invalid PCX run length'),
            (good[:-769] + b'\x01', b'Missing PCX palette'),
            (good[:-384], b'Truncated PCX palette'),
        ]:
            (work / 'bad.pcx').write_bytes(data)
            output = invoke('A:BAD.PCX')
            assert expected in output, (expected, output)
        print('PASS usage, file errors and 11 malformed PCX cases')


if __name__ == '__main__':
    run()
