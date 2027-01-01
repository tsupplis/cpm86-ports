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

HOST = {'-j1': '-1', '-j2': '-2', '-f': '-o'}

def reference(args, one, two):
    """What the host's join prints for the same lines, in byte order."""
    args = [HOST.get(a, a) for a in args]
    with tempfile.TemporaryDirectory() as folder:
        wd = pathlib.Path(folder)
        (wd/'1').write_bytes(one); (wd/'2').write_bytes(two)
        return subprocess.run(['join', *args, '1', '2'], cwd=wd, env=dict(os.environ, LC_ALL='C'),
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

# Default key: pairs, lines without a partner, and the unpaired options.
one = lines('a 1', 'b 2', 'd 4', 'e 5 x')
two = lines('a A', 'c C', 'd D DD', 'f F')
for switches in ([], ['-a1'], ['-a2'], ['-a1', '-a2']):
    check(switches, one, two)
check(['-a'], one, two, reference(['-a1', '-a2'], one, two).replace(b'\n', b'\r\n'))
check([], one, two, b'a 1 A\r\nd 4 D DD\r\n')
check(['-A1'], one, two, b'a 1 A\r\nb 2\r\nd 4 D DD\r\ne 5 x\r\n')

# Runs of the same key: 2 lines meet 3 lines in 6 combinations, in file order.
one = lines('a 0', 'k 1', 'k 2', 'z 9')
two = lines('k x', 'k y', 'k z', 'm m')
check([], one, two, b'k 1 x\r\nk 1 y\r\nk 1 z\r\nk 2 x\r\nk 2 y\r\nk 2 z\r\n')
check(['-a'], one, two, b'a 0\r\nk 1 x\r\nk 1 y\r\nk 1 z\r\nk 2 x\r\nk 2 y\r\nk 2 z\r\nm m\r\nz 9\r\n')
check([], lines('k 1', 'k 2', 'k 3'), lines('k x', 'k y'))
check([], lines('j 0', 'k 1', 'k 2', 'l 1', 'l 2'), lines('k x', 'k y', 'l x', 'l y', 'l z'))
check([], lines('k 1', 'k 2'), lines('k x', 'k y', 'k z'))      # the run ends both files

# Selected keys, separators and output lists.
one = lines('1:ann:x', '2:bob:y', '3:cat:z')
two = lines('p:ann', 'q:bob', 'q2:bob', 'r:dan')
check(['-t:', '-j1', '2', '-j2', '2'], one, two)
check(['-t:', '-j', '2'], one, two, reference(['-t:', '-j1', '2', '-j2', '2'], one, two).replace(b'\n', b'\r\n'))
check(['-t:', '-j1', '2', '-j2', '2', '-f', '2.1,1.1,1.3'], one, two)
check(['-t:', '-j1', '2', '-j2', '2', '-f', '2.1,1.1,1.3'], one, two, b'p:1:x\r\nq:2:y\r\nq2:2:y\r\n')
check(['-t:', '-j1', '2', '-j2', '2', '-a', '-e', '-', '-f', '1.2,2.2,1.1,2.1'], one, two,
      b'ann:ann:1:p\r\nbob:bob:2:q\r\nbob:bob:2:q2\r\ncat:-:3:-\r\n-:dan:-:r\r\n')
check(['-j1', '2', '-j2', '1'], lines('x a', 'y b', 'z c'), lines('a 1', 'c 3'))
# An empty field is a field with a separator character, and blanks run together without one.
check(['-t,'], lines('a,,x', 'b,2,'), lines('a,p', 'b,,q'), b'a,,x,p\r\nb,2,,,q\r\n')
check([], lines('  a   1', 'b\t2'), lines('a  \t A', 'b B  '), b'a 1 A\r\nb 2 B\r\n')
check(['-t%x'], lines('aXb'), lines('aXc'), b'aXbXc\r\n')
check(['-f', '1.1,2.5', '-e', 'NONE'], lines('a 1'), lines('a 2'), b'a NONE\r\n')
# Bytes above 127 sort after ASCII.
check([], b'z 1\n\xe9 2\n', b'a 0\n\xe9 3\n', b'\xe9 2 3\r\n')

# Empty files.
for switches in ([], ['-a']):
    check(switches, b'', lines('a 1'), b'a 1\r\n' if switches else b'')
    check(switches, lines('a 1'), b'', b'a 1\r\n' if switches else b'')
    check(switches, b'', b'', b'')

# CRLF, the CP/M end of text and a missing final newline.
check([], b'a 1\r\nb 2\r\n', b'a x\nb y', b'a 1 x\r\nb 2 y\r\n')
check(['-a'], b'a 1\r\nb 2\x1aignored\r\n', b'b y\r\nc z', b'a 1\r\nb 2 y\r\nc z\r\n')
check(['-a'], b'\x1aignored', b'a 1\n', b'a 1\r\n')
# A run that is read again after the end of text was met.
check([], b'k 1\nk 2\n', b'k x\r\nk y\x1ajunk', b'k 1 x\r\nk 1 y\r\nk 2 x\r\nk 2 y\r\n')

# More than 64 KiB on each side, with runs on both.
random.seed(7)
keys = sorted({'%06d' % random.randrange(10**6) for i in range(3000)})
one = b''.join(('%s left %d padding to make the lines longer\n' % (k, i)).encode()
               for k in keys if int(k) % 3 for i in range(1 + int(k) % 2))
two = b''.join(('%s right %d padding to make the lines longer\n' % (k, i)).encode()
               for k in keys if int(k) % 5 for i in range(1 + int(k) % 3))
assert len(one) > 65536 and len(two) > 65536
check([], one, two)
check(['-a', '-f', '1.1,2.1,1.3,2.3', '-e', '?'], one, two,
      reference(['-a1', '-a2', '-f', '1.1,2.1,1.3,2.3', '-e', '?'], one, two).replace(b'\n', b'\r\n'))
# One run longer than 64 KiB in file 2, read three times.
run = b''.join(b'k %04d padding to make the lines of the run longer\n' % i for i in range(1400))
assert len(run) > 65536
check([], lines('a 0', 'k 1', 'k 2', 'k 3', 'z 9'), b'a x\n' + run + b'z y\n')

# A pair sorted by the shipped SORT.
sort = root.parent/'sort'/'sort.cmd'
sorted_files = {}
for name, data in (('ONE.TXT', lines('pear 3', 'Apple 1', 'fig 2', 'apple 4', 'fig 5')), ('TWO.TXT', lines('fig f', 'Zebra z', 'apple a', 'kiwi k'))):
    p, files = target('.cmd', ['-o', 'OUT.TXT', 'IN.TXT'], {'IN.TXT': data}, program=sort)
    assert p.returncode == 0, p.stderr
    sorted_files[name] = files['OUT.TXT'].split(b'\x1a')[0]
check(['-a'], sorted_files['ONE.TXT'], sorted_files['TWO.TXT'],
      reference(['-a1', '-a2'], sorted_files['ONE.TXT'].replace(b'\r', b''), sorted_files['TWO.TXT'].replace(b'\r', b'')).replace(b'\n', b'\r\n'))

BOTH = {'ONE.TXT': b'a 1\n', 'TWO.TXT': b'a 2\n'}
fails(['ONE.TXT'], {'ONE.TXT': b'a\n'}, 'usage: join')
fails(['-x', 'ONE.TXT', 'TWO.TXT'], BOTH, 'usage: join')
fails(['-o'], {}, 'usage: join')
fails(['-j', '0', 'ONE.TXT', 'TWO.TXT'], BOTH, 'usage: join')
fails(['-j', '21', 'ONE.TXT', 'TWO.TXT'], BOTH, 'usage: join')
fails(['-f', '3.1', 'ONE.TXT', 'TWO.TXT'], BOTH, 'usage: join')
fails(['-f', '1.1,', 'ONE.TXT', 'TWO.TXT'], BOTH, 'usage: join')
fails(['-t', 'ONE.TXT', 'TWO.TXT'], BOTH, 'usage: join')
fails(['ONE.TXT', 'NONE.TXT'], {'ONE.TXT': b'a\n'}, 'cannot open NONE.TXT')
fails(['ONE.TXT', 'TWO.TXT'], {'ONE.TXT': b'a' * 1000 + b'\n', 'TWO.TXT': b'a\n'}, 'line too long')
fails(['ONE.TXT', 'TWO.TXT'], {'ONE.TXT': b'a ' * 21 + b'\n', 'TWO.TXT': b'a\n'}, 'too many fields')

# Console output without -o.
for suffix in ('.cmd', '.com', '2.com'):
    p, files = target(suffix, ['ONE.TXT', 'TWO.TXT'], {'ONE.TXT': lines('a 1', 'b 2'), 'TWO.TXT': lines('b x', 'c y')})
    assert p.stdout.replace(b'\r', b'').rstrip(b'\n') == b'b 2 x', (suffix, p.stdout)
    count += 1
print('%d target checks passed' % count)
PYTEST
