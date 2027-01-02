"""Archives and files that the packing, moving and checking code must survive.

Old crunched entries come from an encoder written here from the format."""
import os
from pathlib import Path
import random
import resource
import signal
import struct
import subprocess
import sys
import tempfile

ROOT = Path(os.environ.get('ARC_BIN', Path(__file__).resolve().parent))
END = b'\x1a\0'


def run(wd, binary, *args, limit=None):
    """Run a program; limit is the largest file it can write, in bytes."""
    def small_disk():
        signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
        resource.setrlimit(resource.RLIMIT_FSIZE, (limit, limit))

    done = subprocess.run(['emu2', str(ROOT / (binary + '.cmd')), *args], cwd=wd,
                          env=dict(os.environ, EMU2_DEFAULT_DRIVE='A:', EMU2_DRIVE_A=str(wd)),
                          stdin=subprocess.DEVNULL, capture_output=True, timeout=5,
                          preexec_fn=small_disk if limit else None,
                          start_new_session='CPM86_TEST_CONSOLE' not in os.environ)
    return (done.stdout + done.stderr).decode('latin1')


def files(wd):
    return {p.name.upper(): p.read_bytes() for p in wd.iterdir()}


def crc16(data):
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = crc >> 1 ^ (0xa001 if crc & 1 else 0)
    return crc


def entry(name, method, body, plain, size=None):
    return (bytes([26, method]) + name.encode('latin1').ljust(13, b'\0') +
            struct.pack('<lHHHl', len(body) if size is None else size,
                        0x5000, 0x1000, crc16(plain), len(plain)) + body)


def methods(archive):
    """Map each entry's name to its packing method."""
    found, at = {}, 0
    while archive[at + 1]:
        found[archive[at + 2:at + 15].split(b'\0')[0].decode()] = archive[at + 1]
        at += 29 + struct.unpack('<l', archive[at + 15:at + 19])[0]
    return found


def run_length(data):
    out, at = bytearray(), 0
    while at < len(data):
        byte, count = data[at], 1
        if byte == 0x90:
            out += b'\x90\0'
        else:
            while count < 255 and data[at + count:at + count + 1] == data[at:at + 1]:
                count += 1
            out += bytes([byte]) * count if count < 3 else bytes([byte, 0x90, count])
        at += count
    return bytes(out)


def old_crunch(data, new_hash):
    """12-bit codes whose values are their positions in a hash table."""
    table, codes, known = [None] * 4096, [], {}

    def add(prefix, letter):
        if new_hash:
            at = ((prefix + letter) & 0xffff) * 15073 & 0xfff
        else:
            at = (((prefix + letter) | 0x800) & 0xffff) ** 2 >> 6 & 0xfff
        if table[at] is not None:
            while table[at]:
                at = table[at]
            free = (at + 101) & 0xfff
            while table[free] is not None:
                free = (free + 1) & 0xfff
            table[at] = free
            at = free
        table[at] = 0
        known[prefix, letter] = at

    for letter in range(256):
        add(0xffff, letter)
    room = 4096 - 256
    current = known[0xffff, data[0]]
    for letter in data[1:]:
        if (current, letter) in known:
            current = known[current, letter]
            continue
        codes.append(current)
        if room:
            add(current, letter)
            room -= 1
        current = known[0xffff, letter]
    codes.append(current)
    bits = ''.join('%03x' % code for code in codes)
    return bytes.fromhex(bits + '0' * (len(bits) % 2))


def squash(data):
    """LZW codes of 9 to 13 bits, without run lengths. Codes are written in
    groups of eight, and a group is cut short when the width changes."""
    known, free, width, group, out = {}, 257, 9, [], bytearray()

    def flush(size):
        out.extend(sum(code << width * n for n, code in enumerate(group)).to_bytes(size, 'little'))
        group.clear()

    current = data[0]
    for letter in data[1:]:
        if (current, letter) in known:
            current = known[current, letter]
            continue
        group.append(current)
        if len(group) == 8:
            flush(width)
        if free > (1 << width) - 1 and width < 13:
            if group:
                flush(width)
            width += 1
        if free < 1 << 13:
            known[current, letter] = free
            free += 1
        current = letter
    group.append(current)
    flush((len(group) * width + 7) // 8)
    return bytes(out)


def skewed(size, seed):
    """Bytes that pack best by squeezing."""
    chance = random.Random(seed)
    return bytes(min(255, int(chance.expovariate(.12))) for _ in range(size))


def pack_and_extract(wd, contents, password=''):
    """Archive the files, delete them, extract them; return the methods."""
    for name, data in contents.items():
        (wd / name).write_bytes(data)
    for first in range(0, len(contents), 8):
        run(wd, 'arc86', 'a' + password, 'T', *list(contents)[first:first + 8])
    for name in contents:
        (wd / name).unlink()
    text = run(wd, 'arc86', 'x' + password, 'T')
    got = files(wd)
    bad = [name for name, data in contents.items() if got.get(name) != data]
    assert not bad, (bad, text[-300:])
    return methods(got['T.ARC'])


def squeezed_files(wd):
    """Sizes around the 2048 byte buffer, with and without a final run."""
    contents = {}
    for size in (128, 1920, 2048, 2176, 3072, 4096, 4224, 6144):
        data = skewed(size, size)
        contents['F%d.DAT' % size] = data
        contents['R%d.DAT' % size] = data[:-60] + b'\x1a' * 60
    used = pack_and_extract(wd, contents)
    assert sum(method == 4 for method in used.values()) >= 8, used


def packed_files(wd):
    """Runs in otherwise incompressible data, at the same sizes."""
    contents = {}
    for size in (1920, 2048, 2176, 4096, 6144):
        noise = random.Random(size).randbytes(size)
        contents['F%d.DAT' % size] = noise[:size - 60] + b'\0' * 60
    used = pack_and_extract(wd, contents)
    assert 3 in used.values(), used


def password_files(wd):
    """Incompressible files need the key from its start."""
    contents = {'F%d.DAT' % size: random.Random(size).randbytes(size)
                for size in (1792, 1920, 2048, 2176)}
    pack_and_extract(wd, contents, 'gsecretx')


def old_crunched(wd):
    """Methods 5, 6 and 7, below and above one 2048 byte buffer."""
    for size in (1200, 9000, 30000):
        words = random.Random(size)
        plain = b' '.join(b'%d' % words.randrange(3000) for _ in range(size))[:size - 60] + b'-' * 60
        for method, body in ((5, old_crunch(plain, False)),
                             (6, old_crunch(run_length(plain), False)),
                             (7, old_crunch(run_length(plain), True))):
            (wd / 'T.ARC').write_bytes(entry('OLD.TXT', method, body, plain) + END)
            text = run(wd, 'arc86', 'xo', 'T')
            got = files(wd).get('OLD.TXT', b'')
            assert got[:size] == plain and not got[size:].strip(b'\x1a'), (method, size, text[-200:])


def squashed(wd):
    """Method 9 up to a full table, between entries of other methods."""
    words = random.Random(9)
    for size in (300, 9000, 60000):
        plain = (b' '.join(b'%d' % words.randrange(3000) for _ in range(size))[:size - 300] + b'-' * 300)
        body = squash(plain)
        stored, old = b'after' * 20, b'old words, old words ' * 40
        (wd / 'T.ARC').write_bytes(
            entry('OLD.TXT', 5, old_crunch(old, False), old) + entry('SQ.TXT', 9, body, plain) +
            entry('Z.TXT', 2, stored, stored) + entry('OLD2.TXT', 5, old_crunch(old, False), old) + END)
        text = run(wd, 'arc86', 'xo', 'T')
        got = files(wd)
        for name, data in (('OLD.TXT', old), ('SQ.TXT', plain), ('Z.TXT', stored), ('OLD2.TXT', old)):
            found = got.get(name, b'')
            assert found[:len(data)] == data and not found[len(data):].strip(b'\x1a\0'), (size, name, text[-200:])


def move_keeps_archive(wd):
    """A drive on one of the names must not hide that they are the same."""
    (wd / 'ONE.TXT').write_bytes(b'1' * 128)
    run(wd, 'arc86', 'a', 'T', 'ONE.TXT')
    (wd / 'TWO.TXT').write_bytes(b'2' * 128)
    run(wd, 'arc86', 'm', 'A:T', '*.TXT', '*.ARC')
    left = files(wd)
    assert list(left) == ['T.ARC'], sorted(left)
    assert sorted(methods(left['T.ARC'])) == ['ONE.TXT', 'TWO.TXT'], methods(left['T.ARC'])


def truncated_archive(wd):
    """Nothing is moved into an archive that cannot be copied whole."""
    noise = random.Random(1).randbytes(1024)
    (wd / 'T.ARC').write_bytes((entry('A.DAT', 2, noise, noise) +
                                entry('B.DAT', 2, noise, noise))[:1280])
    (wd / 'Z.TXT').write_bytes(b'z' * 128)
    before = files(wd)
    text = run(wd, 'arc86', 'm', 'T', 'Z.TXT')
    assert files(wd) == before and 'truncated' in text, (sorted(files(wd)), text)


def merge_damaged(wd):
    """MARC leaves a target that it cannot read alone."""
    data = b'data' * 32
    good = entry('A.DAT', 2, data, data)
    (wd / 'S.ARC').write_bytes(entry('S.DAT', 2, data, data) + END)
    for target in (b'These are my notes.\r\n' * 10, good + b'?' + entry('B.DAT', 2, data, data)[1:] + END):
        (wd / 'NOTES.TXT').write_bytes(target)
        before = files(wd)
        text = run(wd, 'marc86', 'NOTES.TXT', 'S')
        assert files(wd) == before, (sorted(files(wd)), text)


def merge_names_damaged(wd):
    """MARC names the archive that is damaged."""
    data = b'data' * 320
    (wd / 'GOOD.ARC').write_bytes(entry('A.DAT', 2, data, data) + END)
    for body in (entry('B.DAT', 2, data, data)[:640], END[:1] + b'\2B.DAT', b'?' * 128):
        (wd / 'BAD.ARC').write_bytes(body)
        before = files(wd)
        for target, source in (('GOOD', 'BAD'), ('BAD', 'GOOD')):
            text = run(wd, 'marc86', target, source)
            assert files(wd) == before and 'BAD.ARC' in text and 'GOOD.ARC' not in text, (target, text)


def negative_size(wd):
    (wd / 'T.ARC').write_bytes(entry('A.DAT', 2, b'', b'', size=-29) + END)
    text = run(wd, 'arc86', 'l', 'T')
    assert 'header' in text and text.count('A.DAT') < 2, text[-200:]


def stored_wildcards(wd):
    """A stored name is one file here, or is not extracted."""
    data = b'data' * 32
    (wd / 'KEEP.TXT').write_bytes(b'keep')
    for name in ('????????.???', '\xbf' * 8 + '.' + '\xbf' * 3):
        image = entry(name, 2, data, data) + entry('OK.DAT', 2, data, data) + END
        (wd / 'T.ARC').write_bytes(image)
        text = run(wd, 'arc86', 'xo', 'T')
        assert files(wd) == {'KEEP.TXT': b'keep', 'T.ARC': image, 'OK.DAT': data}, (sorted(files(wd)), text)


def disk_full(wd):
    """A file cut short is reported."""
    data = random.Random(2).randbytes(6016)
    (wd / 'T.ARC').write_bytes(entry('A.DAT', 2, data, data) + END)
    text = run(wd, 'arc86', 'x', 'T', limit=5120)
    assert 'rite' in text, text


def convert(wd):
    """c replaces a stored entry by a packed one."""
    data = b'hello hello ' * 64
    (wd / 'T.ARC').write_bytes(entry('A.TXT', 2, data, data) + END)
    text = run(wd, 'arc86', 'c', 'T', 'A.TXT')
    assert methods(files(wd)['T.ARC']) == {'A.TXT': 8} and list(files(wd)) == ['T.ARC'], text
    run(wd, 'arc86', 'x', 'T')
    assert files(wd)['A.TXT'] == data


def no_unused_bytes(wd):
    """An archive ends in the record that holds its end mark."""
    for size in (20096, 65536):
        (wd / 'F.DAT').write_bytes(random.Random(size).randbytes(size))
        run(wd, 'arc86', 'a', 'T', 'F.DAT')
        archive = files(wd)['T.ARC']
        used = 29 + struct.unpack('<l', archive[15:19])[0] + len(END)
        assert archive[used - 2:used] == END and len(archive) == (used + 127) // 128 * 128, (size, used, len(archive))
        (wd / 'T.ARC').unlink()


def crunched_as_before(wd):
    """Crunched data keeps the size and CRC that the build of December 2026 gave,
    below and above 64 KB. The first file has a string that faster code loses."""
    for count, kinds, size, crc in ((6000, 900, 9918, 0x3855), (33000, 40, 30945, 0x655c)):
        words = random.Random(count * 2)
        (wd / 'F.DAT').write_bytes(b''.join(struct.pack('<H', words.randrange(kinds)) for _ in range(count)))
        run(wd, 'arc86', 'a', 'T', 'F.DAT')
        archive = files(wd)['T.ARC']
        body = archive[29:29 + struct.unpack('<l', archive[15:19])[0]]
        assert (archive[1], len(body), crc16(body)) == (8, size, crc), (count, archive[1], len(body), crc16(body))
        (wd / 'T.ARC').unlink()


def many_files(wd):
    for number in range(90):
        (wd / ('M%d.TXT' % number)).write_bytes(b'%d\r\n' % number)
    text = run(wd, 'arc86', 'a', 'T', '*.TXT')
    assert len(methods(files(wd).get('T.ARC', END))) == 90, text[-200:]


CHECKS = [squeezed_files, packed_files, password_files, old_crunched, squashed, move_keeps_archive,
          truncated_archive, merge_damaged, merge_names_damaged, negative_size, stored_wildcards, disk_full,
          convert, no_unused_bytes, crunched_as_before, many_files]

failed = 0
for check in CHECKS:
    with tempfile.TemporaryDirectory() as folder:
        try:
            check(Path(folder))
            print('PASS', check.__name__)
        except (AssertionError, IndexError, subprocess.TimeoutExpired) as problem:
            failed += 1
            print('FAIL', check.__name__, str(problem)[:400])
print('ARC data: %d passed, %d failed' % (len(CHECKS) - failed, failed))
sys.exit(failed != 0)
