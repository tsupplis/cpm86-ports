#!/bin/sh
cd "$(dirname "$0")" || exit 1
python3 - <<'PYTEST'
import os
import pathlib, subprocess, tempfile, random, itertools
root = pathlib.Path.cwd()
count = 0

def target(suffix, args, files, program=None):
    """Run a target binary in a fresh directory; returns the process and the directory's files."""
    with tempfile.TemporaryDirectory() as folder:
        wd = pathlib.Path(folder)
        for name, data in files.items(): (wd/name).write_bytes(data)
        p = subprocess.run(['emu2', str(program or root/(root.name+suffix)), *args],
                           cwd=wd, stdin=subprocess.DEVNULL, start_new_session='CPM86_TEST_CONSOLE' not in os.environ, capture_output=True, timeout=60)
        return p, {f.name.upper(): f.read_bytes() for f in wd.iterdir()}   # emu2 may create lower-case names

def reference(args, one, two):
    """What the host's comm prints for the same lines, in byte order."""
    with tempfile.TemporaryDirectory() as folder:
        wd = pathlib.Path(folder)
        (wd/'1').write_bytes(one); (wd/'2').write_bytes(two)
        return subprocess.run(['comm', *args, '1', '2'], cwd=wd, env=dict(os.environ, LC_ALL='C'),
                              capture_output=True, check=True).stdout

def payload(suffix, raw):
    if suffix != '.cmd': return raw
    data, marker, padding = raw.partition(b'\x1a')
    assert (not raw or marker) and len(raw) % 128 == 0, (suffix, raw[-200:])
    return data

def check(args, one, two, expected=None):
    global count
    if expected is None:
        expected = reference(args, one, two).replace(b'\n', b'\r\n')
    for suffix in ('.cmd', '.com', '2.com'):
        p, files = target(suffix, [*args, '-o', 'OUT.TXT', 'ONE.TXT', 'TWO.TXT'], {'ONE.TXT': one, 'TWO.TXT': two})
        assert p.returncode == 0, (suffix, args, p.stdout, p.stderr)
        got = payload(suffix, files['OUT.TXT'])
        assert got == expected, (suffix, args, got[:300], expected[:300])
        count += 1

def fails(args, files, diagnostic):
    global count
    for suffix in ('.cmd', '.com', '2.com'):
        p, left = target(suffix, args, files)
        assert diagnostic.encode() in p.stdout + p.stderr, (suffix, args, p.stdout, p.stderr)
        if suffix == '2.com': assert p.returncode != 0, (args, p.returncode)
        count += 1

def lines(*items):
    return b''.join(item.encode() + b'\n' for item in items)

SWITCHES = [[]] + [['-' + ''.join(c)] for n in (1, 2, 3) for c in itertools.combinations('123', n)]
PAIRS = [
    (lines('a', 'b', 'c'), lines('a', 'b', 'c')),                   # identical
    (lines('a', 'c', 'e'), lines('b', 'd', 'f')),                   # disjoint
    (lines('a', 'a', 'a', 'b', 'c', 'c'), lines('a', 'b', 'b', 'c', 'c', 'c', 'd')),   # unequal repeats
    (b'', lines('x', 'y')), (lines('x', 'y'), b''), (b'', b''),     # empty
    (lines('a', 'ab', 'b'), lines('a', 'aa', 'ab', 'abc')),         # prefixes
]
for one, two in PAIRS:
    for switches in SWITCHES:
        check(switches, one, two)

# The expected text spelled out once, to pin the tab alignment itself.
check([], lines('a', 'b', 'd'), lines('b', 'c', 'd'), b'a\r\n\t\tb\r\n\tc\r\n\t\td\r\n')
check(['-1'], lines('a', 'b', 'd'), lines('b', 'c', 'd'), b'\tb\r\nc\r\n\td\r\n')
check(['-2'], lines('a', 'b', 'd'), lines('b', 'c', 'd'), b'a\r\n\tb\r\n\td\r\n')
check(['-12'], lines('a', 'b', 'd'), lines('b', 'c', 'd'), b'b\r\nd\r\n')
check(['-3', '-1'], lines('a', 'b', 'd'), lines('b', 'c', 'd'), b'c\r\n')
check(['-13'], lines('a', 'b', 'd'), lines('b', 'c', 'd'), b'c\r\n')

# CRLF, the CP/M end of text and a missing final newline.
check([], b'a\r\nb\r\n', b'a\nb', b'\t\ta\r\n\t\tb\r\n')
check([], b'a\r\nb\x1aignored\r\n', b'b\r\nc', b'a\r\n\t\tb\r\n\tc\r\n')
check([], b'\x1aignored', b'a\n', b'\ta\r\n')

# More than 64 KiB on each side, streamed.
random.seed(7)
words = sorted({('%06d' % random.randrange(10**6)).encode() + b' padding to make the lines longer' for i in range(4000)})
one = b''.join(w + b'\n' for w in words if w[5] % 3)
two = b''.join(w + b'\n' for w in words if w[4] % 2)
assert len(one) > 65536 and len(two) > 65536
check([], one, two)
check(['-12'], one, two)

# A pair sorted by the shipped SORT.
sort = root.parent/'sort'/'sort.cmd'
sorted_files = {}
for name, data in (('ONE.TXT', lines('pear', 'Apple', 'fig', 'apple', 'fig')), ('TWO.TXT', lines('fig', 'Zebra', 'apple', 'kiwi'))):
    p, files = target('.cmd', ['-o', 'OUT.TXT', 'IN.TXT'], {'IN.TXT': data}, program=sort)
    assert p.returncode == 0, p.stderr
    sorted_files[name] = files['OUT.TXT'].split(b'\x1a')[0]
check([], sorted_files['ONE.TXT'], sorted_files['TWO.TXT'],
      reference([], sorted_files['ONE.TXT'].replace(b'\r', b''), sorted_files['TWO.TXT'].replace(b'\r', b'')).replace(b'\n', b'\r\n'))

fails(['ONE.TXT'], {'ONE.TXT': b'a\n'}, 'usage: comm')
fails(['-4', 'ONE.TXT', 'TWO.TXT'], {'ONE.TXT': b'a\n', 'TWO.TXT': b'a\n'}, 'usage: comm')
fails(['-o'], {}, 'usage: comm')
fails(['ONE.TXT', 'NONE.TXT'], {'ONE.TXT': b'a\n'}, 'cannot open NONE.TXT')
fails(['ONE.TXT', 'TWO.TXT'], {'ONE.TXT': b'a' * 1000 + b'\n', 'TWO.TXT': b'a\n'}, 'line too long')

# Console output, paged or not, without -o.
for suffix in ('.cmd', '.com', '2.com'):
    p, files = target(suffix, ['ONE.TXT', 'TWO.TXT'], {'ONE.TXT': lines('a', 'b'), 'TWO.TXT': lines('b', 'c')})
    assert p.stdout.replace(b'\r', b'').rstrip(b'\n') == b'a\n\t\tb\n\tc', (suffix, p.stdout)
    count += 1
print('%d target checks passed' % count)
PYTEST
