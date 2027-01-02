"""Libraries built here, read and changed by the real programs."""
from pathlib import Path
import os
import struct
import subprocess
import sys
import tempfile

ROOT = Path(os.environ.get('LBR_BIN', Path(__file__).resolve().parent))


def run(wd, binary, *args):
    """Return the program's text."""
    done = subprocess.run(['emu2', str(ROOT / (binary + '.cmd')), *args], cwd=wd,
                          env=dict(os.environ, EMU2_DEFAULT_DRIVE='A:', EMU2_DRIVE_A=str(wd)),
                          stdin=subprocess.DEVNULL, capture_output=True, timeout=10,
                          start_new_session='CPM86_TEST_CONSOLE' not in os.environ)
    return (done.stdout + done.stderr).decode('latin1')


def files(wd):
    return {p.name.upper(): p.read_bytes() for p in wd.iterdir()}


def entry(name, offset, length, status=0, rest=b''):
    base, _, ext = name.partition('.')
    return (struct.pack('<B8s3sHH', status, base.ljust(8).encode('latin1'),
                        ext.ljust(3).encode('latin1'), offset, length) + rest.ljust(16, b'\0'))


def library(members, slots=16):
    """Build a library from (name, sectors of data) pairs."""
    offset = slots // 4
    directory = entry('', 0, offset)
    data = b''
    for name, body in members:
        directory += entry(name, offset + len(data) // 128, len(body) // 128)
        data += body
    blank = entry('', 0, 0, 0xff)
    return directory + blank * (slots - len(members) - 1) + data


def sector(letter):
    return letter.encode() * 128


def unsafe_names(wd):
    """A stored wildcard must not delete the user's files."""
    (wd / 'KEEP.TXT').write_bytes(b'keep')
    (wd / 'T.LBR').write_bytes(library([('????????.???', sector('x')), ('OK.TXT', sector('o'))]))
    for binary, args in (('lu86', ('e', 'T')), ('delbr', ('T',))):
        text = run(wd, binary, *args)
        left = files(wd)
        assert left.get('KEEP.TXT') == b'keep' and 'T.LBR' in left, (binary, sorted(left))
        assert left['OK.TXT'] == sector('o') and len(left) == 3, (binary, sorted(left))
        assert 'Unsafe name' in text or 'unsafe name' in text, (binary, text)
        (wd / 'OK.TXT').unlink()


def extract_own_name(wd):
    """A member named like its library must not replace it."""
    image = library([('T.LBR', sector('x')), ('OK.TXT', sector('o'))])
    for binary, args in (('lu86', ('e', 'T')), ('delbr', ('T',))):
        (wd / 'T.LBR').write_bytes(image)
        text = run(wd, binary, *args)
        assert files(wd)['T.LBR'] == image, (binary, text)
        assert files(wd)['OK.TXT'] == sector('o'), (binary, text)


def add_all(wd):
    """u *.* must not store the library in itself."""
    (wd / 'A.TXT').write_bytes(sector('a'))
    for args in (('un16', 'T', '*.*'), ('u', 'T', '*.*'), ('u', 'A:T', '*.*')):
        text = run(wd, 'lu86', *args)
        assert 'is the library, not added' in text, text
        listing = run(wd, 'lu86', 't', 'T').upper()
        assert 'A.TXT' in listing and 'T.LBR' not in listing, listing


def update_after_delete(wd):
    """An update replaces the member, even when an earlier slot is free."""
    (wd / 'T.LBR').write_bytes(library([('A.TXT', sector('a')), ('B.TXT', sector('b'))]))
    (wd / 'B.TXT').write_bytes(sector('n'))
    run(wd, 'lu86', 'd', 'T', 'A.TXT')
    text = run(wd, 'lu86', 'u', 'T', 'B.TXT')
    assert 'Replacing B.TXT' in text, text
    listing = run(wd, 'lu86', 't', 'T')
    assert listing.count('B.TXT') == 1, listing
    (wd / 'B.TXT').unlink()
    run(wd, 'lu86', 'e', 'T')
    assert files(wd)['B.TXT'] == sector('n')


def delete_all(wd):
    """d *.* keeps the directory's own entry, and the library usable."""
    (wd / 'T.LBR').write_bytes(library([('A.TXT', sector('a')), ('B.TXT', sector('b'))]))
    run(wd, 'lu86', 'd', 'T', '*.*')
    assert files(wd)['T.LBR'][0] == 0
    (wd / 'C.TXT').write_bytes(sector('c'))
    run(wd, 'lu86', 'u', 'T', 'C.TXT')
    (wd / 'C.TXT').unlink()
    run(wd, 'lu86', 'e', 'T')
    assert files(wd)['C.TXT'] == sector('c')
    text = run(wd, 'lu86', 'd', 'T', 'A.TXT')
    assert 'not in library' in text, text


def damaged_directory(wd):
    """A directory that LU86 cannot hold is refused."""
    good = bytearray(library([('A.TXT', sector('a'))]))
    for offset, value in ((14, 0), (14, 65), (15, 0x80), (0, 0xff), (12, 1)):
        bad = bytearray(good)
        bad[offset] = value
        (wd / 'T.LBR').write_bytes(bytes(bad) + bytes(65 * 128))
        text = run(wd, 'lu86', 't', 'T')
        assert 'is it a library?' in text, (offset, value, text)
    (wd / 'T.LBR').write_bytes(library([])[:300])
    text = run(wd, 'delbr', 'T')
    assert 'directory' in text, text


def slot_limit(wd):
    (wd / 'A.TXT').write_bytes(sector('a'))
    text = run(wd, 'lu86', 'un256', 'T', 'A.TXT')
    assert 'between 1 and 255' in text, text
    run(wd, 'lu86', 'un255', 'T', 'A.TXT')
    assert files(wd)['T.LBR'][14] == 64


def large_library(wd):
    """Members past sector 32767, and one that would pass sector 65535."""
    for start, name in ((33000, 'FAR.TXT'), (65500, 'END.TXT')):
        with open(wd / 'T.LBR', 'wb') as out:
            out.write(entry('', 0, 1) + entry(name, start, 1) + entry('', 0, 0, 0xff) * 2)
            out.seek(start * 128)
            out.write(sector('f'))
        for binary, args in (('lu86', ('e', 'T')), ('delbr', ('T',))):
            text = run(wd, binary, *args)
            assert files(wd)[name] == sector('f'), (binary, text)
            (wd / name).unlink()
    assert '65500' in run(wd, 'lu86', 'tv', 'T')
    (wd / 'BIG.BIN').write_bytes(bytes(40 * 128))
    before = files(wd)['T.LBR'][:128]
    text = run(wd, 'lu86', 'u', 'T', 'BIG.BIN')
    assert 'too large' in text, text
    assert files(wd)['T.LBR'][:128] == before


def many_members(wd):
    """DELBR extracts every member, not only the first 64."""
    names = ['M%03d.TXT' % n for n in range(100)]
    (wd / 'T.LBR').write_bytes(library([(n, n[1:4].encode().ljust(128)) for n in names], 104))
    text = run(wd, 'delbr', 'T')
    got = files(wd)
    assert [n for n in names if n not in got] == [], text
    assert got['M099.TXT'] == b'099'.ljust(128)


def member_names(wd):
    """Names without an extension, and user/drive prefixes."""
    (wd / 'README').write_bytes(sector('r'))
    (wd / 'F.TXT').write_bytes(sector('f'))
    run(wd, 'lu86', 'un8', 'T', 'READM?', '0/A:F.TXT')
    image = files(wd)['T.LBR']
    assert image[33:44] == b'README     ' and image[65:76] == b'F       TXT', image[:96]


def replaced_details(wd):
    """New contents must not keep the old CRC, dates and pad count."""
    image = bytearray(library([('A.TXT', sector('a'))]))
    image[16:18] = b'\x11\x22'
    image[48:64] = bytes(range(1, 17))
    (wd / 'T.LBR').write_bytes(image)
    (wd / 'A.TXT').write_bytes(sector('n'))
    run(wd, 'lu86', 'u', 'T', 'A.TXT')
    image = files(wd)['T.LBR']
    assert image[16:18] == b'\0\0' and image[48:64] == bytes(16), image[:64]


def reorganize(wd):
    """r keeps the slot count by default and leaves no temporary file."""
    (wd / 'T.LBR').write_bytes(library([('A.TXT', sector('a')), ('B.TXT', sector('b')),
                                        ('C.TXT', sector('c')), ('D.TXT', sector('d'))]))
    run(wd, 'lu86', 'd', 'T', 'A.TXT')
    text = run(wd, 'lu86', 'r', 'T')
    assert sorted(files(wd)) == ['T.LBR'], text
    image = files(wd)['T.LBR']
    assert image[14] == 4 and len(image) == 7 * 128, (image[14], len(image))
    (wd / 'E.TXT').write_bytes(sector('e'))
    run(wd, 'lu86', 'rn7', 'T')
    run(wd, 'lu86', 'u', 'T', 'E.TXT')
    text = run(wd, 'lu86', 'rn3', 'T')
    assert 'Not enough room' in text, text
    assert sorted(files(wd)) == ['E.TXT', 'T.LBR'], files(wd).keys()


def library_wildcard(wd):
    """The library itself must be one file."""
    (wd / 'A.LBR').write_bytes(library([('A.TXT', sector('a'))]))
    (wd / 'B.TXT').write_bytes(sector('b'))
    before = files(wd)
    text = run(wd, 'lu86', 'un8', '*', 'B.TXT')
    assert 'library name' in text and files(wd) == before, text


def squeezed(children=((-66, -257),), bits=b'\x02'):
    """Encode the single letter A, or the given tree."""
    body = (struct.pack('<HH', 0xff76, 65) + b'X.TXT\0' + struct.pack('<H', len(children)) +
            b''.join(struct.pack('<hh', *pair) for pair in children) + bits)
    return body + bytes(-len(body) % 128)


def typed(wd, body, name='A.TXT', following=sector('n')):
    """LBRTYPE's output for one member, without its heading."""
    (wd / 'T.LBR').write_bytes(library([(name, body), ('N.TXT', following)]))
    return run(wd, 'lbrtype', 'T', name).replace('\r', '').split('\n', 2)[2]


def type_text(wd):
    """Text ends at Ctrl-Z or at the member's end, not in the next member."""
    full = b'x' * 255 + b'\n'
    for body, shown in ((b'hello\x1a'.ljust(128, b'\x1a'), 'hello'), (full, full.decode())):
        text = typed(wd, body)
        assert text.strip() == shown.strip(), text
    last = typed(wd, sector('l'), following=b'')
    assert last.strip() == 'l' * 128, last


def type_squeezed(wd):
    """Squeezed, empty, damaged and misnamed members all end."""
    assert typed(wd, squeezed(), 'X.TQT').split() == ['X.TXT', 'A']
    assert typed(wd, squeezed((), b''), 'X.TQT').split() == ['X.TXT']
    assert 'Premature End of File' in typed(wd, squeezed(((0, 0),), b''), 'X.TQT')
    assert 'No room' in typed(wd, squeezed(((0, 0),) * 300), 'X.TQT')
    cut = struct.pack('<HH', 0xff76, 65) + b'X.TXT\0' + struct.pack('<H', 100)
    assert 'Premature End of File' in typed(wd, cut.ljust(128, b'\0'), 'X.TQT')
    for plain in (b'plain\x1a', b'vplain\x1a'):
        text = typed(wd, plain.ljust(128, b'\x1a'), 'X.TQT')
        assert text.strip() == plain[:-1].decode(), text


def exit_status(wd):
    """Errors, and failures to close a member, end with a nonzero status."""
    good = library([('A.TXT', sector('a'))])
    for binary, args in (('tests/testlu', ('e', 'T')), ('tests/testdel', ('T',))):
        (wd / 'T.LBR').write_bytes(good)
        assert 'EXIT 0' in run(wd, binary, '0', *args), binary
        mode = '3' if binary.endswith('lu') else '1'
        text = run(wd, binary, mode, *args)
        assert 'clos' in text and 'EXIT 0' not in text and 'EXIT' in text, (binary, text)
        (wd / 'T.LBR').write_bytes(library([('?.TXT', sector('a'))]))
        text = run(wd, binary, '0', *args)
        assert 'EXIT 0' not in text and 'EXIT' in text, (binary, text)


CHECKS = [unsafe_names, extract_own_name, add_all, update_after_delete, delete_all,
          damaged_directory, slot_limit, large_library, many_members, member_names,
          replaced_details, reorganize, library_wildcard, type_text, type_squeezed,
          exit_status]

failed = 0
for check in CHECKS:
    with tempfile.TemporaryDirectory() as folder:
        try:
            check(Path(folder))
            print('PASS', check.__name__)
        except (AssertionError, KeyError, subprocess.TimeoutExpired) as problem:
            failed += 1
            print('FAIL', check.__name__, str(problem)[:300])
print('LBR directory: %d passed, %d failed' % (len(CHECKS) - failed, failed))
sys.exit(failed != 0)
