"""Persistence, injected write failures, and damaged or very large databases."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(os.environ.get('NDBM_BIN', Path(__file__).resolve().parent / 'tests'))
PAGE = 1024


def run(wd, program, *args):
    done = subprocess.run(['emu2', str(ROOT / program), *args], cwd=wd,
                          stdin=subprocess.DEVNULL, capture_output=True, timeout=10)
    text = (done.stdout + done.stderr).decode('latin1')
    assert 'FAIL:' not in text, (program, args, text)
    return text


def page(words, tail=b''):
    """A page with these leading words and last bytes."""
    data = bytearray(PAGE)
    struct.pack_into('<%dh' % len(words), data, 0, *words)
    data[PAGE - len(tail):] = tail
    return bytes(data)


DAMAGED = {
    'offsets past the page': page([2, 3000, 2900]),
    'too many items': page([2000]),
    'negative count': page([-2, 1, 1]),
    'odd count': page([1, 1020]),
    'negative offset': page([2, 1022, -20000], b'x\0'),
    'growing offsets': page([4, 1022, 100, 3000, 2990], b'x\0'),
    'items over the offsets': page([4, 1022, 1000, 900, 6], b'x\0'),
}

for ext in ('cmd', 'com'):
    with tempfile.TemporaryDirectory() as folder:
        wd = Path(folder)
        (wd / 'BINARY.pag').touch()
        (wd / 'BINARY.dir').touch()
        assert 'INTEGRITY PASS' in run(wd, 'testdb.' + ext)
        pages = next(wd.glob('*.[pP][aA][gG]'))
        assert pages.stat().st_size > PAGE, 'multi-page case was not exercised'
        print(ext + ': multi-page binary persistence, replacement, deletion, iteration, and failed writes PASS')
        assert 'FAULT PASS' in run(wd, 'testfail.' + ext)
        print(ext + ': split and replacement write failures PASS')
        for case, name, body in [('0', 'empty', b''), ('1', 'very large', b'')] + [
                ('2', name, body) for name, body in DAMAGED.items()]:
            for old in wd.glob('EDGE.*'):
                old.unlink()
            (wd / 'EDGE.pag').write_bytes(body)
            (wd / 'EDGE.dir').touch()
            assert 'EDGE PASS' in run(wd, 'testedge.' + ext, case), name
            if body:
                assert (wd / 'EDGE.pag').read_bytes() == body, name
        print(ext + ': empty, very large and %d damaged databases PASS' % len(DAMAGED))
