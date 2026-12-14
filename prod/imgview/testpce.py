"""Run the shipping CMD against real EGA and VGA emulation on private disks."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from test import HERE, COLORS, bars, bmp, pcx

ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from pceguest import Guest

PROMPT = r'^\s*0?A>\s*$'


def run(*args):
    subprocess.run(args, cwd=ROOT, timeout=30, check=True)


def exercise(g, adapter, name):
    bitmap = name in ('four', 'eight')
    planar = name in ('plane', 'four')
    mode = 16 if adapter == 'ega' else (18 if planar else 19)
    extension = '.bmp' if bitmap else '.pcx'
    g.type('b:imgview b:' + name + extension + '\n')
    for _ in range(120):
        g.monitor('c 500000')
        g.monitor('save mode.bin bin 40:49 1')
        if (g.work / 'mode.bin').read_bytes() == bytes([mode]):
            break
    else:
        raise AssertionError((name, mode, g.screen()))
    # Wait until the last white stripe reaches the bottom row. Verify
    # every byte of the centered image, including the surrounding margins.
    sw, sh = {16: (640, 350), 18: (640, 480), 19: (320, 200)}[mode]
    # The wide fixture is 1280 x 16, exactly 2:1 on EGA or 4:1 on VGA.
    width, height = (sw, sw // 80) if name in ('wide', 'eight') else (128, 48)
    line = b''.join(bytes(c) * (width // 8) for c in COLORS)
    side = bytes((sw - width) // 2 * 3)
    margin = bytes((sh - height) // 2 * sw * 3)
    body = (side + line + side) * height
    if bitmap:
        # A red first row detects vertical inversion and off-by-one sampling.
        body = side + bytes(COLORS[1]) * width + side + body[sw * 3:]
    expected = margin + body + margin
    for _ in range(100):
        g.monitor('c 1000000')
        g.monitor('m term.screenshot bars.ppm')
        data = (g.work / 'bars.ppm').read_bytes()
        header = f'P6\n{sw} {sh}\n255\n'.encode()
        if not data.startswith(header):
            continue
        frame = data[len(header):]
        if frame == expected:
            break
        end = len(frame) - len(margin) - len(side)
        if not bitmap and frame[end-3:end] == bytes(COLORS[-1]):
            start = end - len(line)
            raise AssertionError((name, [tuple(frame[i:i+3]) for i in range(start, end, 48)]))
    else:
        raise AssertionError((name, 'incomplete frame', data[:30]))
    # A normal letter and Space used to be ignored after rendering.
    key = {'index': 'space', 'wide': 'esc', 'four': 'esc'}.get(name, 'a')
    g.monitor('key ' + key)
    g.until(PROMPT)


def main():
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        shutil.copytree(ROOT / 'rom', work / 'rom')
        raw = work / 'logical.img'
        run(sys.executable, 'tools/pack_floppy_320.py', raw, '--format', 'cpm86-320',
            '--boot', 'ref/bootsect.bin', '--loader', 'ref/loader.bin')
        (work / 'plane.pcx').write_bytes(bars(True))
        (work / 'index.pcx').write_bytes(bars(False))
        # Index zero is red, but the unused margins must still be black.
        tint = bytearray(bars(False))
        tint[-768:-765] = bytes(COLORS[1])
        (work / 'tint.pcx').write_bytes(tint)
        # VGA has already copied all rows when the marker is checked.
        (work / 'lost.pcx').write_bytes(bars(False)[:-769] + bytes([1]))
        (work / 'wide.pcx').write_bytes(pcx(False, [[x // 160 for x in range(1280)]] * 16))
        rows = [[1] * 128] + [[x // 16 for x in range(128)]] * 47
        (work / 'four.bmp').write_bytes(bmp(4, rows, False, 8))
        rows = [[1] * 1280] + [[248 + x // 160 for x in range(1280)]] * 15
        (work / 'eight.bmp').write_bytes(bmp(8, rows))
        (work / 'short.bmp').write_bytes(bmp(8, rows)[:-2048])
        # A valid planar header enters graphics before this invalid first run.
        (work / 'bad.pcx').write_bytes(bars(True)[:128] + b'\xc0')
        run('cpmcp', '-f', 'cpm86-320', raw, HERE / 'imgview.cmd',
            *sorted(work.glob('*.pcx')), *sorted(work.glob('*.bmp')), '0:')
        run(sys.executable, 'tools/pack_floppy_order.py', 'twist', raw, work / 'data.img')
        for system, boot in [('cpm86', 'cpm86-1.1.img'), ('ccpm86', 'ccpm86-3.1.img')]:
            cfg = (ROOT / (system + '.cfg')).read_text().split('disk {')[0]
            (work / 'test.cfg').write_text(cfg.replace('sdl:lowpass=5000', 'null') +
                'disk { drive=0 type="auto" file="boot.img" }\n'
                'disk { drive=1 type="auto" file="data.img" }\n')
            for adapter in ('ega', 'vga'):
                shutil.copyfile(ROOT / 'ref' / boot, work / 'boot.img')
                g = Guest(work, adapter)
                try:
                    g.until(PROMPT)
                    for name in ('plane', 'index', 'tint', 'wide', 'four', 'eight'):
                        exercise(g, adapter, name)
                        print('PASS', system, adapter, name, flush=True)
                    errors = [('bad.pcx', 'Invalid PCX run length'),
                              ('lost.pcx', 'Missing PCX palette'),
                              ('short.bmp', 'Truncated BMP raster')]
                    for name, message in errors:
                        g.type('b:imgview b:' + name + '\n')
                        g.until(message)
                        g.until(PROMPT)
                        print('PASS', system, adapter, name, 'recovery', flush=True)
                finally:
                    g.close()


if __name__ == '__main__':
    main()
