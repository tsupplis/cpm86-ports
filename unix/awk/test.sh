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

SUFFIXES = ('.cmd', '2.exe')

def reference(program, inputs):
    """What the host's awk prints for the same program and files."""
    with tempfile.TemporaryDirectory() as folder:
        wd = pathlib.Path(folder)
        (wd/'p').write_bytes(program)
        for i, data in enumerate(inputs): (wd/str(i)).write_bytes(data)
        return subprocess.run(['awk', '-f', 'p', *[str(i) for i in range(len(inputs))]], cwd=wd,
                              env=dict(os.environ, LC_ALL='C'), capture_output=True, check=True).stdout

def payload(suffix, raw):
    if suffix != '.cmd': return raw
    data, marker, padding = raw.partition(b'\x1a')
    assert (not raw or marker) and len(raw) % 128 == 0, (suffix, raw[-200:])
    return data

def run(suffix, program, inputs, options=('-o', 'OUT.TXT')):
    files = {'P.AWK': program}
    for i, data in enumerate(inputs): files['IN%d.TXT' % i] = data
    return target(suffix, [*options, 'P.AWK', *['IN%d.TXT' % i for i in range(len(inputs))]], files)

def check(program, *inputs, expected=None, unordered=False):
    """The target prints what the reference awk does, or the text spelled out."""
    global count
    program = program.encode() if isinstance(program, str) else program
    inputs = [i.encode() if isinstance(i, str) else i for i in inputs]
    if expected is None:
        expected = reference(program, inputs).replace(b'\n', b'\r\n')
    elif isinstance(expected, str):
        expected = expected.encode().replace(b'\n', b'\r\n')
    for suffix in SUFFIXES:
        p, files = run(suffix, program, inputs)
        assert p.returncode == 0, (suffix, program, p.stdout, p.stderr)
        got = payload(suffix, files.get('OUT.TXT', b''))
        if unordered: got, wanted = sorted(got.split(b'\r\n')), sorted(expected.split(b'\r\n'))
        else: wanted = expected
        assert got == wanted, (suffix, program, got[:400], wanted[:400])
        count += 1

def fails(program, *inputs, diagnostic, status=2, options=('-o', 'OUT.TXT'), output=None):
    """The target stops with the message and status; output is what it wrote before, None for no file."""
    global count
    program = program.encode() if isinstance(program, str) else program
    for suffix in SUFFIXES:
        p, files = run(suffix, program, [i.encode() for i in inputs], options)
        assert diagnostic.encode() in p.stdout + p.stderr, (suffix, program, p.stdout, p.stderr)
        if suffix != '.cmd': assert p.returncode == status, (program, p.returncode)
        if output is None: assert 'OUT.TXT' not in files, (suffix, program)
        else: assert payload(suffix, files['OUT.TXT']) == output.encode().replace(b'\n', b'\r\n'), (suffix, files['OUT.TXT'])
        count += 1

SALES = '''east apples 12 1.50
west pears 7 2.25
east pears 3 2.00
north apples 20 1.45
west apples 1 1.60
east plums 40 0.30
'''

# Field selection, with the record and its counters.
check('{ print $2, $1 }', SALES)
check('{ print NR, NF, $0 }', SALES)
check('{ print $NF, $(NF-1), $(1) }', SALES)
check('{ print NR ": " $1 "-" $2 }', SALES)
check('BEGIN { FS = ":" } { print $2, NF }', 'a:b:c\n::x\nno separator\n\n')
check('BEGIN { FS = "\\t" } { print $2 }', 'a b\tc d\te\n')
check('BEGIN { OFS = "-"; ORS = "|\\n" } { print $1, $2 }', SALES)
check('{ $2 = "fruit"; print; print NF }', SALES)
check('BEGIN { OFS = ":" } { $3 = $3 * 2; print }', SALES)
check('END { print NR }', SALES, SALES)

# Patterns: expressions, regular expressions, ranges and combinations.
check('$3 > 10', SALES)
check('$1 == "east" { print $2 }', SALES)
check('$1 != "east" && $3 < 10 { print $2 }', SALES)
check('$3 > 30 || $1 == "north"', SALES)
check('!($1 == "east")', SALES)
check('/pears/', SALES)
check('/^w/ { print $2 }', SALES)
check('/s 1?[0-9] / { print NR }', SALES)
check('/^(east|north) +a/', SALES)
check('/p[el]+[a-z]*s/ { print $2 }', SALES)
check('/[^a-z ]\\.[0-9]0$/', SALES)
check('$2 ~ /^p/ { print $2 }', SALES)
check('$2 !~ /^p/ { print $2 }', SALES)
check('$4 ~ /\\.5/', SALES)
check('/a.*e.*s/', SALES)
check('/x*/ { n++ } END { print n }', SALES)
check('/\\// { print "slash" } /\\$/ { print "dollar" } /a\\tb/ { print "tab" }', 'a/b\nc$\na\tb\n')
check('/\\101/', 'xAx\nB\n')
check('/west/, /north/', SALES)
check('NR == 2, NR == 4 { print NR, $1 }', SALES)
check('/north/, /nothing/', SALES)
check('NR % 2 == 0', SALES)

# Grouped totals with arrays, in any order.
check('{ qty[$1] += $3 } END { for (r in qty) print r, qty[r] }', SALES, unordered=True)
check('{ n[$2]++; v[$2] += $3 * $4 } END { for (f in n) printf "%-8s %2d %8.2f\\n", f, n[f], v[f] }', SALES, unordered=True)
check('{ seen[$1] = 1 } END { for (k in seen) c++; print c }', SALES)
check('{ a[NR] = $2 } END { for (i = NR; i > 0; i--) print a[i] }', SALES)
check('{ t += $3 } END { print t, t / NR }', SALES)

# Arithmetic and the conversions between numbers and strings.
check('BEGIN { print 1 + 2 * 3, (1 + 2) * 3, 7 / 2, 7 % 3, -7 % 3, -3 + 1, 2 - -2 }')
check('BEGIN { x = 5; x += 2; print x; x -= 1; print x; x *= 3; print x; x /= 4; print x; x %= 2; print x }')
check('BEGIN { i = 1; print i++, i, ++i, i--, i, --i }')
check('BEGIN { print 1e3, 1.5e-2, .5, 5., 1E2, 100000 * 100000, 1 / 3, 2147483648, 123456.789 }')
check('BEGIN { print 0.1 + 0.2, 1e6, 1e-5, 1234567.8, 16777217 + 1, -0.5 }')
check('BEGIN { print "10" + "5", "a" + 0, 1 " " 2, 1 2 }')
check('BEGIN { print length("hello"), length(12345), int(7.9), int(-7.9), int("12") }')
check('BEGIN { printf "%.4f %.4f %.4f\\n", sqrt(2), exp(1), log(10) }')
check('{ print length, length($1) }', SALES)
check('$3 == 12.0 { print "number" } $2 == "apples" { print "string" } $1 < "f" { print "before" }', SALES)
check('BEGIN { if (x == 0) print "zero"; if (x == "") print "empty"; if (!x) print "false"; x = "0"; if (x) print "true" }')
check('{ s = s $1 } END { print s }', 'a\nb\nc\n')

# Strings: substr, index, split, sprintf and printf.
check('BEGIN { s = "hello world"; print substr(s, 7), substr(s, 1, 5), substr(s, 0, 2), substr(s, 10, 9), "[" substr(s, 20) "]" }')
check('BEGIN { print index("hello", "ll"), index("hello", "z"), index("", "a"), index("abc", "") }')
check('BEGIN { n = split("a b  c", p); print n, p[1], p[2], p[3]; n = split("x:y::z", q, ":"); print n, q[3] "|" q[4]; print split("", e) }')
check('BEGIN { x = sprintf("%d-%s-%5.2f", 42, "abc", 3.14159); print x, length(x) }')
check('BEGIN { printf "%5d|%-5d|%05d|%x|%o|%c|%10s|%-10s|%.2s|%%|\\n", 42, 42, 42, 255, 8, 65, "ab", "cd", "xyz" }')
check('BEGIN { printf "%e|%f|%g|%g|%g|%10g|%-10g|%.3g\\n", 1234.5, 1234.5, 0.1, 1e6, 1e-5, 2.5, 2.5, 3.14159 }')
check('BEGIN { printf "no newline"; printf "\\n%s %s\\n", "two", "args" }')
check('BEGIN { printf "%d %d %d\\n", 2147483647, -2147483647, 3.99 }')
check('BEGIN { print "tab\\there", "quote\\"q", "back\\\\slash", "line\\nbreak" }')

# Statements and the layout of a program.
check("""BEGIN {
	# a comment line
	i = 0	# and a comment after a statement
	while (i < 5) {
		i++
		if (i == 2) continue
		if (i == 4) break
		print "i", i
	}
	for (j = 0; j < 3; j++) print "j", j
	for (;;) { k++; if (k > 2) break }
	print k
	if (k == 3) print "three"; else print "other"
	if (k == 4) {
		print "four"
	} else
		print "not four"
	x = 1 + \\
	    2
	print x
}
""")
check('{ if ($3 > 10) { big++; next }; small++ }\nEND { print big, small }\n', SALES)
check('NR == 1 { next } { print } NR == 3 { exit }\nEND { print "end" }', SALES)
check('BEGIN { print "only" }')
check('BEGIN { print "b" }\n\n\n# comment\n\n{ print }\n\nEND { print "e" }\n', 'x\n')
check('{ print }; { print $1 }', 'a b\n')
check('/a/ { print "A" }\n/b/ { print "B" }', 'ab\nb\n')
check('NR == 1 { getline; print "after", $1 } { print $1 }', 'a\nb\nc\n')
check('BEGIN { RS = "" } { print NR ": " $1 "," $2 "," NF }', 'a b\nc\n\nd\ne f\n\n\ng\n')
check('BEGIN { RS = ";" } { print NR, $1 }', 'a;b;c')
check('BEGIN { OFMT = "%.2f" } { print $1 / 3 }', '1\n10\n')

# Several files, empty input, CRLF, the CP/M end of text, a missing last newline.
check('{ print NR, $1 }', 'a\n', '', 'b\nc\n')
check('{ print } END { print NR }', '')
# With no input file the console is read: lines as typed, ended by Ctrl-Z.
for suffix in SUFFIXES:
    for typed, expected in ((b'x y\n\x1a\n', b'b\r\nx y\r\ne 1\r\n'), (b'\x1a\n', b'b\r\ne 0\r\n')):
        with tempfile.TemporaryDirectory() as folder:
            wd = pathlib.Path(folder)
            (wd/'P.AWK').write_bytes(b'BEGIN { print "b" } { print } END { print "e", NR }')
            p = subprocess.run(['emu2', str(root/('awk'+suffix)), '-o', 'OUT.TXT', 'P.AWK'], cwd=wd, input=typed, capture_output=True, timeout=60)
            got = payload(suffix, {f.name.upper(): f.read_bytes() for f in wd.iterdir()}['OUT.TXT'])
            assert p.returncode == 0 and got == expected, (suffix, typed, got, p.stdout, p.stderr)
            count += 1
check('{ print NF ":" $2 ":" length }', b'a b\r\nc d\r\n', expected='2:b:3\n2:d:3\n')
check('{ print $1 } END { print NR }', b'a\r\nb\x1aignored\r\nmore\r\n', expected='a\nb\n2\n')
check('{ print $1 } END { print NR }', b'\x1aignored', b'x', expected='x\n1\n')
check('{ print $1 } END { print NR }', 'a\nb')
check(b'{ print $2 }\r\nEND { print "done" }\r\n\x1a{ print "never" }', 'a b\n', expected='b\ndone\n')

# Where this awk differs from the reference: a string is a number only when all of it is.
check('BEGIN { x = "3x"; print x + 1, int("12abc"), "10" + "5", "a" + 0 }', expected='1 0 15 0\n')
check('{ while (getline) n++; print NR, n, "[" $0 "]" }', 'a\nb\nc\n', expected='3 2 []\n')
# Ties round away from zero.
check('BEGIN { printf "%.0f %.0f %.1f\\n", 0.5, 2.5, 2.25 }', expected='1 3 2.3\n')

# print > and >> write other files, each opened once.
for suffix in SUFFIXES:
    p, files = run(suffix, b'{ print $1 > "ONE.TXT"; print $2 > "TWO.TXT" } END { printf "%d\\n", NR > "ONE.TXT"; print "out" }', [b'a b\nc d\n'])
    assert p.returncode == 0, (suffix, p.stderr)
    assert payload(suffix, files['ONE.TXT']) == b'a\r\nc\r\n2\r\n' and payload(suffix, files['TWO.TXT']) == b'b\r\nd\r\n', (suffix, files)
    assert payload(suffix, files['OUT.TXT']) == b'out\r\n', (suffix, files)
    count += 1
    old = b'old\r\n' + (b'\x1a' * 123 if suffix == '.cmd' else b'')     # as each system keeps a text file
    p, files = target(suffix, ['P.AWK', 'IN.TXT'], {'P.AWK': b'{ print $1 >> "LOG.TXT" }', 'IN.TXT': b'new\n', 'LOG.TXT': old})
    assert p.returncode == 0 and payload(suffix, files['LOG.TXT']) == b'old\r\nnew\r\n', (suffix, p.stderr, files)
    count += 1

# Long inputs: more than 64 KiB, and totals over them.
random.seed(18)
big = ''.join('%s %d %d.%02d\n' % (random.choice(['red', 'green', 'blue', 'grey']), i, random.randrange(1000), random.randrange(100)) for i in range(5000))
assert len(big) > 65536
check('{ n[$1]++; s[$1] += $3 } END { for (k in n) printf "%s %d %.2f\\n", k, n[k], s[k] }', big, unordered=True)
check('$2 % 1000 == 0 { print NR, $0 } END { print NR }', big)
check('/e.*e/ { c++ } END { print c }', big)
# The longest record and the most fields.
check('{ print length, NF }', 'x' * 1023 + '\n' + 'f ' * 99 + '\n')

# Programs that are not awk, or not this awk.
fails('{ print $1', 'a\n', diagnostic='awk: syntax error near line 1')
fails('BEGIN { x = 1 +* 2 }', diagnostic='awk: syntax error near line 1')
fails('{ print }\n{ if x print }\n', 'a\n', diagnostic='near line 2')
fails('BEGIN { print "unterminated }', diagnostic='awk: newline in string near line 1')
fails('/ab\nc/', diagnostic='awk: newline in regular expression near line 1')
fails('/[ab\n]/', diagnostic='awk: newline in character class near line 1')
fails(b'/caf\xe9/', diagnostic='awk: regular expressions take ASCII characters only near line 1')
fails('{ print | "sort" }', diagnostic='awk: syntax error near line 1')
fails('function f(x) { return x }', diagnostic='awk: syntax error near line 1')
fails('BEGIN { print 2 ^ 3 }', diagnostic='awk: syntax error')
fails('BEGIN { ' + 'x' * 151 + ' = 1 }', diagnostic='is too long near line 1')
fails('BEGIN { x = "' + 'x' * 151 + '" }', diagnostic='is too long near line 1')
check('BEGIN { ' + 'x' * 150 + ' = "' + 'y' * 150 + '"; print ' + 'x' * 150 + ' }')

# Programs that stop while they run: what was printed before is kept.
fails('{ print $1; print 1 / $2 }', '4 2\n5 0\n6 3\n', diagnostic='awk: division by zero\r\n record number 2', output='4\n0.5\n5\n')
fails('{ print 1 % $1 }', '0\n', diagnostic='awk: division by zero', output='')
fails('{ $0 = "x" }', 'a\n', diagnostic="awk: can't set $0", output='')
fails('{ print $100 }', 'a\n', diagnostic='awk: trying to access field 100')
fails('{ i = 100; print $i }', 'a\n', diagnostic='awk: trying to access field 100', output='')
fails('{ print NF }', 'x' * 1024 + '\n', diagnostic="awk: record `xxxxxxxxxxxxxxxxxxxx...' too long", output='')
fails('{ print NF }', 'f ' * 100 + '\n', diagnostic='has too many fields', output='')
fails('{ $1 = $0 $0; print }', 'y' * 600 + ' z\n', diagnostic='awk: built giant record', output='')
fails('{ printf "%s%s\\n", $0, $0 }', 'y' * 600 + '\n', diagnostic='makes too long a line', output='')
fails('BEGIN { printf "%2000d%2000d\\n", 1, 2 }', diagnostic='makes too long a line', output='')
fails('BEGIN { printf "%d %d\\n", 1 }', diagnostic='awk: not enough arguments in printf', output='')
fails('BEGIN { for (k in x) print k }', diagnostic='awk: x is not an array', output='')
fails('BEGIN { x[1] = 1; print x }', diagnostic='awk: illegal reference to array x', output='')
fails('{ print $1 > $1 }', 'A\nB\nC\nD\nE\nF\n', diagnostic='awk: too many output files', output='')
# exit in BEGIN ends the program; elsewhere END still runs.
fails('BEGIN { print "a"; exit 3 } END { print "end" }', diagnostic='', status=3, output='a\n')
fails('{ print; exit 4 } END { print "end" }', 'a\nb\n', diagnostic='', status=4, output='a\nend\n')
fails('{ exit } END { exit 1 }', 'a\n', diagnostic='', status=1, output='')

# Memory runs out with a message, after an amount worth having.
for suffix in SUFFIXES:
    p, files = run(suffix, b'BEGIN { for (;;) { a[n++] = "0123456789012345678901234567890123456789"; if (n % 50 == 0) print n } }', [])
    assert b'awk: out of memory' in p.stdout + p.stderr and (suffix == '.cmd' or p.returncode == 2), (suffix, p.stdout[-200:], p.stderr)
    held = int(payload(suffix, files['OUT.TXT']).split()[-1])
    assert held >= 350, (suffix, held)
    count += 1
# A long run frees what it no longer needs.
check('BEGIN { for (i = 0; i < 20000; i++) { s = sprintf("%d:%s", i, "text"); t = s s; n = split(t, p, ":") } print i, t, n }')

# The command line.
def command(args, files, diagnostic, status):
    global count
    for suffix in SUFFIXES:
        p, left = target(suffix, args, files)
        assert diagnostic.encode() in p.stdout + p.stderr, (suffix, args, p.stdout, p.stderr)
        if suffix != '.cmd': assert p.returncode == status, (args, p.returncode)
        assert 'OUT.TXT' not in left, (suffix, args)
        count += 1

ONE = {'P.AWK': b'{ print }', 'IN.TXT': b'a\n'}
command([], {}, 'usage: awk', 2)
command(['-o', 'OUT.TXT'], {}, 'usage: awk', 2)
command(['-x', 'P.AWK', 'IN.TXT'], ONE, 'usage: awk', 2)
command(['P.AWK', 'IN.TXT', '-o'], ONE, 'usage: awk', 2)
command(['-?'], {}, 'usage: awk', 0)
command(['-o', 'OUT.TXT', 'NONE.AWK', 'IN.TXT'], ONE, "awk: cannot open NONE.AWK", 2)

# Console output without -o, and options after the operands.
for suffix in SUFFIXES:
    p, files = target(suffix, ['P.AWK', 'IN.TXT'], {'P.AWK': b'{ print $2, $1 }', 'IN.TXT': b'a b\nc d\n'})
    assert p.stdout.replace(b'\r', b'').rstrip(b'\n') == b'b a\nd c', (suffix, p.stdout)
    p, files = target(suffix, ['P.AWK', 'IN.TXT', '-O', 'OUT.TXT'], {'P.AWK': b'{ print $2, $1 }', 'IN.TXT': b'a b\nc d\n'})
    assert payload(suffix, files['OUT.TXT']) == b'b a\r\nd c\r\n', (suffix, files)
    count += 2
    # A missing input file is met when the program reaches it.
    p, files = target(suffix, ['-o', 'OUT.TXT', 'P.AWK', 'IN.TXT', 'NONE.TXT'], {'P.AWK': b'{ print }', 'IN.TXT': b'a\n'})
    assert b"awk: cannot open NONE.TXT" in p.stdout + p.stderr and (suffix == '.cmd' or p.returncode == 2), (suffix, p.stdout, p.stderr)
    count += 1
print('%d target checks passed' % count)
PYTEST
