"""Run native programs in isolation. emu2 can return zero on guest errors."""
from pathlib import Path
import subprocess
import sys
import tempfile

from regen import generate


def run(*args):
    p = subprocess.run(args, cwd=work, stdin=subprocess.DEVNULL,
                       capture_output=True, timeout=20)
    output = (p.stdout + p.stderr).replace(b'\r', b'').strip()
    if p.returncode:
        raise AssertionError((args, output))
    return output


def lex(*args):
    return run('emu2', 'lex.cmd', *args)


def compile_cmd(name, *sources):
    run('aztec43_acc', '-target=cpm86', '-I.', '-Osize', '-squeeze',
        '-o', name, *sources)
    assert (work / name).is_file()


def execute(name, data, expected):
    (work / 'input.txt').write_bytes(data)
    result = run('emu2', name)
    assert result == expected, (name, data, result, expected)


SPEC = br'''DIG [0-9]
%s ALT
%%
"!"
^"Hi"$       { puts("Hello"); }
"if"         { puts("Keyword"); }
"ab"/":"     { puts("Prefix"); }
[a-z]+       { printf("Word %s\n", yytext); }
{DIG}{2}     { printf("Pair %s\n", yytext); }
"@"          { BEGIN ALT; }
<ALT>"X"     { BEGIN INITIAL; puts("Mode"); }
[ \t]+       ;
\n           { puts("NL"); }
.            { printf("Byte %d\n", (unsigned char)yytext[0]); }
%%
'''

DRIVER = br'''int yywrap(void) { return 1; }
int main(void)
{
    yyin = fopen("input.txt", "r");
    if (!yyin) return 1;
    return yylex();
}
'''

SPEC += DRIVER


def classic_rules():
    rules = br'''%%
a{0,2}b      { printf("Range %s\n", yytext); }
xy{2}        { puts("Classic"); }
"%"          |
"&"          |
"#"          { /* } **/ puts("Shared"); }
[a-z]+       { printf("Word %s\n", yytext); }
[ ]          ;
%%
'''
    (work / 'rules.l').write_bytes(rules + DRIVER)
    for flag, name in (('-N', 'rules.cmd'), ('-F', 'plain.cmd')):
        msg = lex(flag, 'RULES')
        assert not msg, msg
        compile_cmd(name, 'lexyy.c')
        execute(name, b'b ab aab aaab xyxy xyy %&#',
                b'Range b\nRange ab\nRange aab\nWord aaab\nClassic\nWord xyy\n'
                b'Shared\nShared\nShared')
    print('PASS zero minimum, classic precedence, shared actions and comments')


def scanner():
    spec = work / 'mixed.l'
    spec.write_bytes(SPEC.replace(b'\n', b'\r\n') + b'\x1a' + b'x' * 128)
    source = work / 'lexyy.c'
    for flag in ('-V', '-v', '-N', '-n', '-F', '-f', '-vN', '-nV'):
        msg = lex(flag, 'A:MiXeD.L')
        assert (b'output slots' in msg) == (flag[-1].upper() == 'V'), (flag, msg)
        assert b'Error' not in msg, msg
        raw = source.read_bytes().rstrip(b'\x1a')
        assert b'\n' not in raw.replace(b'\r\n', b'')
        assert b'puts("Keyword")' in raw and b'Plan 9 Foundation' in raw
        assert (b'define YYOPTIM' in raw) == (flag.upper() != '-F')
        if flag in ('-V', '-f'):
            name = 'fast.cmd' if flag == '-f' else 'scan.cmd'
            compile_cmd(name, 'lexyy.c')
            execute(name, b'Hi\r\n!if ifx ab: 12 @X X \x80\xff\n\x1aignored',
                    b'Hello\nNL\nKeyword\nWord ifx\nPrefix\nByte 58\nPair 12\nMode\n'
                    b'Byte 88\nByte 128\nByte 255\nNL')
            execute(name, b'if\x00ignored', b'Keyword')
            execute(name, b'a' * 200, b'Lex token too long')
    saved = source.read_bytes()
    for flag in ('-T', '-t'):
        assert lex(flag, 'mixed') == raw.replace(b'\r', b'').strip()
        assert source.read_bytes() == saved
    print('PASS scanner, packed and unpacked tables, command tails')

    for args in [(), ('-Z', 'mixed'), ('-', 'mixed'), ('toolongxx',),
                 ('missing',), ('mixed', 'mixed'), ('lexyy.c',), ('*.l',)]:
        assert b'(Error)' in lex(*args), args
        assert source.read_bytes() == saved
    for ending in (b'', b'\n', b'\n%%\n', b'\n\n\x1a'):
        spec.write_bytes(b'%%\na |\nb |' + ending)
        msg = lex('mixed')
        assert b'Missing rule after shared action' in msg, msg
        assert source.read_bytes() == saved and not (work / 'lexyy.tmp').exists()
    for data in (b'%%\na { /* unterminated **', b'', b'%%\n[ab', b'%%\na {', b'%option x\n%%\n',
                 b'x' * 520, b'%%\n' + b'(' * 160 + b'a ;\n', b'%%\n' + b'a' * 1001 + b' ;\n',
                 b'X {X}\n%%\n{X} ;\n', b'%%\n' + b'keyword ;\n' * 90):
        spec.write_bytes(data)
        msg = lex('mixed')
        assert b'(Error)' in msg, (data[:30], msg)
        assert source.read_bytes() == saved and not (work / 'lexyy.tmp').exists()
    spec.write_bytes(SPEC)
    for name in ('lexyy.tmp', 'lexyy.bak'):
        other = work / name
        other.write_bytes(b'keep')
        assert b'(Error)' in lex('mixed')
        assert other.read_bytes() == b'keep' and source.read_bytes() == saved
        other.unlink()
    binary = Path('lex.cmd').read_bytes()
    offset = binary.rindex(b'LTPL')
    for bad in (b'BAD!', b'LTPL\xff\xff'):
        (work / 'lex.cmd').write_bytes(binary[:offset] + bad + binary[offset+len(bad):])
        assert b'invalid scanner template' in lex('mixed')
        assert source.read_bytes() == saved
    (work / 'lex.cmd').write_bytes(binary)
    print('PASS malformed input, size limits, protected output and template checks')


def calculator(yacc):
    assert generate(yacc) == Path('parser.c').read_bytes(), 'stale parser.c'
    (work / 'yacc.cmd').write_bytes(Path(yacc).read_bytes())
    for name in ('calc.y', 'calc.l'):
        (work / name).write_bytes(Path(name).read_bytes())
    assert not run('emu2', 'yacc.cmd', '-D', 'CALC.Y')
    assert not lex('CALC')
    compile_cmd('calc.cmd', 'ytab.c', 'lexyy.c')
    for expr, expected in [(b'2+3*4', b'RESULT 14'), (b'(7+5)*2', b'RESULT 24'),
                           (b'20-3-2', b'RESULT 15'), (b'12+34', b'RESULT 46'),
                           (b'1+', b'REJECT')]:
        execute('calc.cmd', expr + b'\r\n\x1aignored', expected)
    print('PASS bootstrap and five Lex + Yacc calculator cases')


with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    (work / 'lex.cmd').write_bytes(Path('lex.cmd').read_bytes())
    scanner()
    classic_rules()
    if len(sys.argv) > 1 and sys.argv[1]:
        calculator(sys.argv[1])
