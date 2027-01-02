"""Error handling, address range and file safety of tinasm.cmd under emu2."""
from pathlib import Path
import os
import subprocess
import tempfile

CMD = Path(os.environ.get('TINASM', Path(__file__).with_name('tinasm.cmd'))).resolve()
failed = 0


def assemble(source, *args, fmt='bin', output='O.BIN', files=()):
    """Return the messages and the files left, by upper-case name."""
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        (work / 'T.ASM').write_text(source)
        for name, content in files:
            (work / name).write_bytes(content)
        try:
            p = subprocess.run(['emu2', str(CMD), '-f', fmt, 'T.ASM', '-o', output, *args],
                               cwd=work, stdin=subprocess.DEVNULL, capture_output=True, timeout=10,
                               env=dict(os.environ, EMU2_DEFAULT_DRIVE='A:', EMU2_DRIVE_A=folder))
            text = (p.stdout + p.stderr).decode('latin1')
        except subprocess.TimeoutExpired:
            text = 'TIMEOUT'
        return text, {f.name.upper(): f.read_bytes() for f in work.iterdir()}


def check(name, ok, detail):
    global failed
    print('PASS' if ok else 'FAIL', name)
    if not ok:
        failed += 1
        print('    ', detail)


def accepts(name, source, expected, **kw):
    """The output is expected, padded to whole records with Ctrl-Z."""
    text, files = assemble(source, **kw)
    got = files.get('O.BIN', b'')
    ok = 'Error' not in text and len(got) == -(-len(expected) // 128) * 128 and \
        got[:len(expected)] == expected and not got[len(expected):].strip(b'\x1a')
    check(name, ok, (text, len(got), got[:32].hex()))


def rejects(name, source, message, **kw):
    """An error leaves no output file."""
    text, files = assemble(source, **kw)
    check(name, message in text and 'O.BIN' not in files, (text, sorted(files)))


rejects('bad db expression', 'db 1,+\n', 'bad expression at line 1')
rejects('bad dw expression', 'dw 1,+\n', 'bad expression at line 1')
rejects('unterminated string', 'db "abc\n', 'unterminated string at line 1')
rejects('undefined label in dw', 'dw nosuch\n', "undefined label 'NOSUCH'")
rejects('unknown instruction', 'jzz 1\n', "Undefined instruction 'JZZ 1'")
rejects('unknown instruction, no letter', '?? 1\n', "Undefined instruction")
rejects('unknown instruction, last letter', 'zzz\n', "Undefined instruction 'ZZZ")

accepts('align at an aligned address', 'db 1,2,3,4\nalign 4\ndb 5\n', bytes([1, 2, 3, 4, 5]))
accepts('align pads', 'db 1\nalign 4\ndb 5\n', b'\x01\x90\x90\x90\x05')
rejects('align 0', 'db 1\nalign 0\n', 'bad alignment')

accepts('org across 8000h', 'org 0x7ff0\ndb 1\norg 0x8010\nx: dw x\n',
        b'\x01' + bytes(31) + b'\x10\x80')
rejects('org backward above 8000h', 'org 0x9000\ndb 1\norg 0x8000\ndb 1\n', 'Backward address')
rejects('org backward across 8000h', 'org 0x8000\ndb 1\norg 0x7000\ndb 1\n', 'Backward address')
accepts('exactly 64K', 'times 0x8000 db 1\ntimes 0x8000 db 2\n', b'\1' * 32768 + b'\2' * 32768)
rejects('one byte over 64K', 'times 0x8000 db 1\ntimes 0x8000 db 2\ndb 3\n', 'past 64K')
rejects('negative repeat count', 'db 1,2,3,4\ntimes 2-($-$$) db 0\n', 'past 64K')

# The 8080-model header holds the length in paragraphs: code and zero page.
text, files = assemble('org 0x100\ntimes 33000 db 1\n', fmt='cmd', output='O.CMD')
image = files.get('O.CMD', bytes(16))
paragraphs = (0x100 + 33000 + 15) // 16
check('CMD over 32K', 'Error' not in text and image[0] == 1 and
      int.from_bytes(image[1:3], 'little') == paragraphs and
      image[384:384 + 33000] == b'\1' * 33000, (text, len(image), image[:16].hex()))

accepts('jump aliases', ''.join('x%d: %s x%d\n' % (n, m, n) for n, m in enumerate(
    'jae jna jnae jp jnp jnge jnl jng jnle'.split())),
    b''.join(bytes([op, 0xfe]) for op in (0x73, 0x76, 0x72, 0x7a, 0x7b, 0x7c, 0x7d, 0x7e, 0x7f)))

source = 'db 1\n'
for name, output, args in (('output', 'T.ASM', ()), ('output with drive', 'A:T.ASM', ()),
                           ('listing', 'O.BIN', ('-l', 'T.ASM'))):
    text, files = assemble(source, *args, output=output)
    check(name + ' names the source', files['T.ASM'] == source.encode() and
          'is also a source' in text, (text, files))
for directive in ('%include', 'incbin'):
    text, files = assemble('db 1\n%s "I.INC"\n' % directive, output='I.INC',
                           files=[('I.INC', b'db 2\n')])
    check('output names the %s file' % directive, files['I.INC'] == b'db 2\n' and
          'is also a source' in text, (text, files))
text, files = assemble(source, '-l', 'O.BIN')
check('listing names the output', 'same file' in text and 'O.BIN' not in files, (text, files))
text, files = assemble('jzz\n' * 130, files=[('O.BIN', b'previous')])
check('output not opened yet survives errors', files.get('O.BIN') == b'previous', (text[-80:],))

print('%d failed' % failed if failed else 'all checks passed')
raise SystemExit(failed != 0)
