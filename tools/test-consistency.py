#!/usr/bin/env python3
"""Cross-port checks. Run all tools, or name tools to check.

    python3 tools/test-consistency.py
    python3 tools/test-consistency.py grep sed

Requires emu2 and the binaries built by each tool's make test target.
"""
import argparse
import os
import pathlib
import select
import subprocess
import tempfile
import time

TOOLS = ('awk', 'comm', 'diff', 'grep', 'join', 'sed', 'tr', 'uniq', 'sort')
# Binaries checked by default: CP/M-86, DOS 1, and a DOS 2 build that exposes exit codes.
DEFAULT_SUFFIXES = ('.cmd', '.com', '2.com')
# awk is too large for a DOS .com.
SUFFIXES = {'awk': ('.cmd', '2.exe')}
# Tools that read the console when no input file is named.
CONSOLE_READERS = ('awk', 'grep', 'sed', 'sort', 'tr', 'uniq')
# Files a tool needs beside its input.
COMPANIONS = {'awk': {'P.AWK': b'{ print }\n'}}
REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent


def check_tool(tool):
    root = REPO_ROOT / 'unix' / tool
    suffixes = SUFFIXES.get(tool, DEFAULT_SUFFIXES)
    checks = 0

    def run(suffix, args, files, expected, status=0):
        nonlocal checks
        with tempfile.TemporaryDirectory() as folder:
            wd = pathlib.Path(folder)
            for name, data in {**COMPANIONS.get(tool, {}), **files}.items():
                (wd/name).write_bytes(data)
            proc = subprocess.run(['emu2', str(root/(tool+suffix)), *args],
                                  cwd=wd, stdin=subprocess.DEVNULL, start_new_session='CPM86_TEST_CONSOLE' not in os.environ,
                                  capture_output=True, timeout=10)
            if suffix.startswith('2'):
                assert proc.returncode == status, (tool, suffix, args, proc.returncode, proc.stdout, proc.stderr)
            if expected is None:
                # Invalid options must leave the requested destination untouched.
                assert not (wd/'OUT.TXT').exists()
                checks += 1
                return
            raw = (wd/'OUT.TXT').read_bytes()
            if suffix == '.cmd':
                payload, marker, padding = raw.partition(b'\x1a')
                assert (not raw or marker) and len(raw) % 128 == 0, (tool, raw)
            else:
                payload = raw
            assert payload == expected, (tool, suffix, args, files, raw, expected)
            checks += 1

    def operands():
        return {'tr':['a','b','IN.TXT'], 'uniq':['IN.TXT'],
                'sort':['IN.TXT'], 'grep':['.','IN.TXT'],
                'sed':['S/A/B/G','IN.TXT'], 'diff':['IN.TXT','NEW.TXT'],
                'comm':['IN.TXT','NEW.TXT'], 'join':['-a','IN.TXT','NEW.TXT'],
                'awk':['P.AWK','IN.TXT']}[tool]

    def answer(suffix, args, message, status):
        """The text a tool gives for a command line, and the status of the DOS 2 build."""
        nonlocal checks
        with tempfile.TemporaryDirectory() as folder:
            wd = pathlib.Path(folder)
            for name, data in {**COMPANIONS.get(tool, {}), 'IN.TXT': b'a\n', 'NEW.TXT': b'a\n'}.items():
                (wd/name).write_bytes(data)
            proc = subprocess.run(['emu2', str(root/(tool+suffix)), *args],
                                  cwd=wd, stdin=subprocess.DEVNULL, start_new_session='CPM86_TEST_CONSOLE' not in os.environ,
                                  capture_output=True, timeout=10)
            said = (proc.stdout + proc.stderr).decode('latin1')
            # A message is the first thing said, and starts with the tool's name or "usage:".
            assert said.startswith(message), (tool, suffix, args, said)
            if suffix.startswith('2'):
                assert proc.returncode == status, (tool, suffix, args, proc.returncode, said)
            checks += 1

    # The same mistake gets the same answer from every tool: 2 is trouble,
    # 1 is left for a result such as grep's no match.
    for suffix in suffixes:
        answer(suffix, ['-?'], 'usage: ' + tool, 0)
        answer(suffix, ['-z', *operands()], 'usage: ' + tool, 2)
        answer(suffix, [*operands(), '-o'], 'usage: ' + tool, 2)
        if tool == 'sed':
            answer(suffix, ['Y/A/', 'IN.TXT'], 'sed: command garbled', 2)
        # "-" is a file name like any other, not the console.
        answer(suffix, [*operands()[:-1], '-'], tool + ': cannot open -', 2)
        answer(suffix, [*operands()[:-1], 'NONE.TXT'], tool + ': cannot open NONE.TXT', 2)
        if suffix.startswith('2'):    # a path only DOS 2 refuses
            answer(suffix, ['-o', 'Q:\\NO\\OUT.TXT', *operands()], tool + ': cannot create Q:\\NO\\OUT.TXT', 2)

    # Without an input file these read the console: lines as typed, ended by Ctrl-Z.
    if tool in CONSOLE_READERS:
        for suffix in suffixes:
            with tempfile.TemporaryDirectory() as folder:
                wd = pathlib.Path(folder)
                for name, companion in COMPANIONS.get(tool, {}).items():
                    (wd/name).write_bytes(companion)
                proc = subprocess.run(['emu2', str(root/(tool+suffix)), '-o', 'OUT.TXT', *operands()[:-1]],
                                      cwd=wd, input=b'a\na\n\x1a\n', capture_output=True, timeout=10)
                raw = {f.name.upper(): f.read_bytes() for f in wd.iterdir()}['OUT.TXT']
                expected = b'b\r\nb\r\n' if tool in ('tr', 'sed') else b'a\r\n' if tool == 'uniq' else b'a\r\na\r\n'
                assert raw.split(b'\x1a')[0] == expected, (tool, suffix, raw, proc.stdout, proc.stderr)
                checks += 1

    for suffix in suffixes:
        for data in (b'a\na\n', b'a\r\na\r\n', b'a\na', b'a\na\x1aignored\r\n', b''):
            files={'IN.TXT':data, 'NEW.TXT':b'a\r\na\r\n' if data else b''}
            result=(b'b\r\nb\r\n' if tool in ('tr','sed') else b'a\r\n' if tool == 'uniq' else b'a\r\na\r\n') if data else b''
            if tool == 'diff': result=b''
            if tool == 'comm' and data: result=b'\t\ta\r\n'*2
            if tool == 'join' and data: result=b'a\r\n'*4    # two lines meet two
            run(suffix, ['-o','OUT.TXT',*operands()], files, result, 1 if tool=='grep' and not data else 0)
            # Options are taken wherever they stand.
            run(suffix, [*operands(),'-O','OUT.TXT'], files, result, 1 if tool=='grep' and not data else 0)
        # More than a screenful proves -o wins in either argument order.
        data=b'a\n'*30
        files={'IN.TXT':data,'NEW.TXT':b'b\n'*30}
        if tool in ('tr','sed'): result=b'b\r\n'*30
        elif tool == 'uniq':
            files['IN.TXT']=b''.join(('%02d\n'%i).encode() for i in range(30))
            result=files['IN.TXT'].replace(b'\n',b'\r\n')
        elif tool == 'diff': result=b'1,30c1,30\r\n'+b'< a\r\n'*30+b'---\r\n'+b'> b\r\n'*30
        elif tool == 'comm': result=b'a\r\n'*30+b'\tb\r\n'*30
        elif tool == 'join': result=b'a\r\n'*30+b'b\r\n'*30
        else: result=b'a\r\n'*30
        for upper in (False,True):
            o,p=('-O','-P') if upper else ('-o','-p')
            for flags in ([o,'OUT.TXT',p],[p,o,'OUT.TXT']):
                run(suffix,[*flags,*operands()],files,result,1 if tool=='diff' else 0)
        if tool == 'diff':
            for old,new in [(b'a\r\nb',b'a\nb\r\n'), (b'a\nb\x1aignored\n',b'a\r\nb\r\n')]:
                run(suffix,['-o','OUT.TXT','IN.TXT','NEW.TXT'],{'IN.TXT':old,'NEW.TXT':new},b'')
            run(suffix,['-o','OUT.TXT','IN.TXT','NEW.TXT'],{'IN.TXT':b'a\r\nx','NEW.TXT':b'a\ny'},b'2c2\r\n< x\r\n---\r\n> y\r\n',1)
        if tool == 'sed':
            for script in (b's/a/b/g\r\n',b's/a/b/g',b's/a/b/g\x1ainvalid\n'):
                run(suffix,['-f','SCRIPT.TXT','-o','OUT.TXT','IN.TXT'],{'SCRIPT.TXT':script,'IN.TXT':b'a\r\na'},b'b\r\nb\r\n')
            run(suffix,['-n','-o','OUT.TXT','$P','IN.TXT'],{'IN.TXT':b'a\r\nb'},b'b\r\n')
            run(suffix,['-o','OUT.TXT','P','IN.TXT','NEW.TXT'],{'IN.TXT':b'a\x1aignored\n','NEW.TXT':b'b\n'},b'a\r\na\r\nb\r\nb\r\n')
        if tool == 'uniq':
            run(suffix, ['-c', '-o', 'OUT.TXT', 'IN.TXT'],
                {'IN.TXT': b'a\n' * 32768}, b'32768 a\r\n')
            run(suffix, ['-u', '-o', 'OUT.TXT', 'IN.TXT'],
                {'IN.TXT': b'a\n' * 65537}, b'')
        if tool == 'sed':
            run(suffix, ['-n', '-o', 'OUT.TXT', '$P', 'IN.TXT', 'EMPTY.TXT'],
                {'IN.TXT': b'first\nlast\n', 'EMPTY.TXT': b''}, b'last\r\n')
        if tool == 'grep':
            run(suffix, ['-c', '-o', 'OUT.TXT', '^', 'IN.TXT'],
                {'IN.TXT': b'x' * 1023 + b'\n'}, b'1\r\n')
            run(suffix,['-h','-o','OUT.TXT','.','IN.TXT','NEW.TXT'],{'IN.TXT':b'a\x1aignored\n','NEW.TXT':b'b'},b'a\r\nb\r\n')

    if tool == 'diff':
        for suffix in suffixes:
            old = ['line%03d %s'%(i,'x'*30) for i in range(300)]
            new = old[:]; new[130]='replacement'
            expected=('131c131\r\n< '+old[130]+'\r\n---\r\n> replacement\r\n').encode()
            run(suffix,['-o','OUT.TXT','IN.TXT','NEW.TXT'],
                {'IN.TXT':('\r\n'.join(old)).encode(),'NEW.TXT':('\n'.join(new)+'\n').encode()},expected,1)
            for flags in (['-D','%NAME'],['-d%NAME']):
                run(suffix,[*flags,'-o','OUT.TXT','IN.TXT','NEW.TXT'],
                    {'IN.TXT':b'a\r\nx','NEW.TXT':b'a\ny'},
                    b'a\r\n#ifndef NAME\r\nx\r\n#else NAME\r\ny\r\n#endif NAME\r\n',1)
            run(suffix,['-o','OUT.TXT','-D'],{},None,2)

    if tool == 'sed':
        for suffix in suffixes:
            run(suffix,['-n','-f','SCRIPT.TXT','-o','OUT.TXT','IN.TXT'],
                {'SCRIPT.TXT':b'N\np\n','IN.TXT':b'a\r\nb'},b'a\r\nb\r\n')
            run(suffix,['-f','SCRIPT.TXT','-o','OUT.TXT','IN.TXT'],
                {'SCRIPT.TXT':b'r EXTRA.TXT\r\n','IN.TXT':b'a\r\n','EXTRA.TXT':b'b\r\nc\x1aignored'},b'a\r\nb\r\nc')
            for flag in ('-f','-e'):
                run(suffix,['-o','OUT.TXT',flag],{},None,2)

    # Read until the prompt, then stop the emulator: no synthetic key is assumed.
    # This checks physical newline counts, including less common output modes.
    for suffix in suffixes:
        variants=[[]]
        if tool == 'diff': variants += [['-c'],['-e'],['-D%NAME']]
        if tool == 'sed': variants += [['-n','-e','%N','-e','P']]
        for flags in variants:
            with tempfile.TemporaryDirectory() as folder:
                wd=pathlib.Path(folder)
                data=b''.join(('a%02d\n'%i).encode() for i in range(30))
                (wd/'IN.TXT').write_bytes(data)
                (wd/'NEW.TXT').write_bytes(data.replace(b'a',b'b'))
                for name, companion in COMPANIONS.get(tool, {}).items():
                    (wd/name).write_bytes(companion)
                args=['-p',*flags,*operands()]
                if tool == 'sed' and flags: args=['-p',*flags,'IN.TXT']
                proc=subprocess.Popen(['emu2',str(root/(tool+suffix)),*args],cwd=wd,
                                      stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
                captured=b''
                deadline=time.monotonic()+5
                try:
                    while b'[more]' not in captured and time.monotonic()<deadline:
                        ready,_,_=select.select([proc.stdout],[],[],0.1)
                        if ready:
                            block=os.read(proc.stdout.fileno(),65536)
                            if not block: break
                            captured+=block
                    before,marker,after=captured.partition(b'[more]')
                    assert marker and before.count(b'\n')==23, (tool,suffix,flags,captured)
                    checks+=1
                finally:
                    if proc.poll() is None: proc.terminate()
                    try:
                        proc.communicate(timeout=2)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                        proc.communicate()
    print('%s: %d consistency checks passed' % (tool,checks))

    return checks


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('tools', nargs='*', metavar='TOOL',
                        help='tools to check (default: all)')
    args = parser.parse_args()
    unknown = sorted(set(args.tools) - set(TOOLS))
    if unknown:
        parser.error('unknown tool(s): %s; choose from %s' %
                     (', '.join(unknown), ', '.join(TOOLS)))
    total = sum(check_tool(tool) for tool in (args.tools or TOOLS))
    print('%d consistency checks passed in total' % total)


if __name__ == '__main__':
    main()
