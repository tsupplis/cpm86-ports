"""Run the shipping viewer on disposable CP/M disks."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from pceguest import Guest, KEYS

KEYS["-"] = "minus"

PROMPT = r'^\s*0?A>\s*$'


def run(*args):
    subprocess.run(args, cwd=ROOT, timeout=30, check=True)


def frame(g, width, height):
    g.monitor('m term.screenshot plot.ppm')
    image = (g.work / 'plot.ppm').read_bytes()
    header = f'P6\n{width} {height}\n255\n'.encode()
    return image[len(header):] if image.startswith(header) else b''


def exercise(g, adapter, name, capture):
    width = 720 if adapter == 'hgc' else 640
    height = {'vga': 480, 'ega': 350, 'cga': 200, 'hgc': 348}[adapter]
    cmd = 'b:hpglview ' + ('-c ' if adapter == 'cga' and name == 'bridge' else '')
    g.type(cmd + 'b:' + name + '.plt\n')

    # Look for the last stroke, not a frame that happens to be stable
    # while the next file record is being read. Coordinates refer to VGA.
    white = bytes([255, 255, 255])
    marks = {
        'encoded': [(320, 470, white), (550, 240, bytes([255, 85, 85])),
                    (320, 10, bytes([85, 255, 85]))],
        'probe': [(90, 240, white), (262, 182, bytes([255, 85, 85])),
                  (361, 142, bytes([85, 255, 85]))],
        'studio': [(431, 140, bytes([255, 255, 85])),
                   (450, 407, bytes([255, 255, 85])),
                   (550, 407, bytes([85, 255, 255]))],
        'meter': [(183, 240, bytes([255, 85, 85])),
                  (43, 410, bytes([85, 255, 255]))],
        'orrery': [(186, 312, white)],
        'bridge': [(544, 330, bytes([255, 85, 255]))],
    }

    def visible(x, y, color):
        if adapter == 'cga':
            color = white
        row = round(y * height / 480)
        col = round(x * width / 640)
        for r in range(row - 2, row + 3):
            for c in range(col - 1, col + 2):
                i = 3 * (r * width + c)
                pixel = data[i:i+3]
                if adapter == 'hgc':
                    if any(pixel):
                        return True
                elif pixel == color:
                    return True
        return False

    for _ in range(60):
        g.monitor('c 3000000')
        data = frame(g, width, height)
        if data and all(visible(*mark) for mark in marks[name]):
            break
    else:
        raise AssertionError((name, len(data), g.screen()))
    if capture:
        shutil.copyfile(g.work / 'plot.ppm', capture / (name + '-' + adapter + '.ppm'))
    g.monitor('key a' if name == 'probe' else 'key esc')
    g.until(PROMPT)


def cancel(g, adapter):
    # The first frame encloses the drawing. Interrupt during the solid
    # sectors, before the final bar graph and its border are painted.
    width = 720 if adapter == 'hgc' else 640
    height = {'vga': 480, 'ega': 350, 'cga': 200, 'hgc': 348}[adapter]
    g.type('b:hpglview b:meter.plt\n')
    for _ in range(60):
        g.monitor('c 1000000')
        data = frame(g, width, height)
        if not data:
            continue
        row = round(240 * height / 480)
        band = data[3*width*row:3*width*(row+1)]
        if sum(v != 0 for v in band) > 30:
            break
    else:
        raise AssertionError(('meter did not start', g.screen()))
    g.monitor('key esc')
    g.until(PROMPT)


def main():
    capture = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        shutil.copytree(ROOT / 'rom', work / 'rom')
        # Three sides of a 100-unit square. Split the first base-64
        # value across records and switch to base 32 for the last side.
        encoded = work / 'encoded.plt'
        encoded.write_bytes(b'PE'.ljust(127) + b'G\xc2\xbf:\xc3\xbf\x1aG\xc2'
                            b'7:eHe_;\x1a')
        raw = work / 'logical.img'
        run(sys.executable, 'tools/pack_floppy_320.py', raw, '--format', 'cpm86-320',
            '--boot', 'ref/bootsect.bin', '--loader', 'ref/loader.bin')
        run('cpmcp', '-f', 'cpm86-320', raw, HERE / 'hpglview.cmd', encoded,
            *sorted((HERE / 'samples').glob('*.plt')), '0:')
        run(sys.executable, 'tools/pack_floppy_order.py', 'twist', raw, work / 'data.img')
        for system, boot in [('ccpm86', 'ccpm86-3.1.img'), ('cpm86', 'cpm86-1.1.img')]:
            cfg = (ROOT / (system + '.cfg')).read_text().split('disk {')[0]
            (work / 'test.cfg').write_text(cfg.replace('sdl:lowpass=5000', 'null') +
                'disk { drive=0 type="auto" file="boot.img" }\n'
                'disk { drive=1 type="auto" file="data.img" }\n')
            for adapter in ('hgc', 'cga', 'ega', 'vga'):
                shutil.copyfile(ROOT / 'ref' / boot, work / 'boot.img')
                g = Guest(work, adapter)
                if adapter == 'hgc':
                    g.text_segment = 'b000'
                try:
                    g.until(PROMPT)
                    g.monitor('save equipment.bin bin 40:10 1')
                    equipment = (work / 'equipment.bin').read_bytes()[0]
                    print(system, adapter, '8087 flag', bool(equipment & 2), flush=True)
                    if adapter == 'vga':
                        cancel(g, adapter)
                        print('PASS', system, adapter, 'cancel', flush=True)
                    for name in ('encoded', 'studio', 'meter', 'orrery', 'bridge', 'probe'):
                        exercise(g, adapter, name, capture)
                        print('PASS', system, adapter, name, flush=True)
                finally:
                    g.close()


if __name__ == '__main__':
    main()
