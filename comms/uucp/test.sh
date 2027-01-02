#!/bin/sh
# Regression tests for the CP/M-86 uuencode/uudecode port.
#
# emu2 does NOT fold the command tail (unlike the real CCP), so filenames
# and arguments are passed as-is.  We use lowercase throughout.

cd "$(dirname "$0")" || exit 1

LC_ALL=C
export LC_ALL

TIMEOUT=10
fail=0

for binary in uuencode.cmd uuencode.com uudecode.cmd uudecode.com; do
	if [ ! -f "$binary" ]; then
		echo "$binary missing, run make first" >&2
		exit 1
	fi
done

trap 'rm -rf unsafe; rm -f in.bin big.bin big.txt enc.txt out.bin out.tmp err.tmp testfile' EXIT INT TERM

pass() { printf 'PASS  %s\n' "$1"; }
blame() {
	printf 'FAIL  %s\n' "$1"
	printf '        %s\n' "$2"
	fail=1
}

# 256-byte binary: all byte values 0x00..0xff
python3 -c "import sys; sys.stdout.buffer.write(bytes(range(256)))" > in.bin

echo "== uuencode.com | uudecode.cmd =="
emu2 uuencode.com in.bin testfile > enc.txt 2>/dev/null
timeout --foreground $TIMEOUT emu2 uudecode.cmd -o out.bin enc.txt > out.tmp 2>/dev/null < /dev/null
if cmp -s in.bin out.bin; then
	pass "uudecode.cmd decodes uuencode.com output correctly"
else
	blame "uudecode.cmd decodes uuencode.com output correctly" "output differs from input"
fi

echo "== uuencode.cmd | uudecode.com =="
timeout --foreground $TIMEOUT emu2 uuencode.cmd in.bin testfile > enc.txt 2>/dev/null < /dev/null
emu2 uudecode.com -o out.bin enc.txt 2>/dev/null
if cmp -s in.bin out.bin; then
	pass "uuencode.cmd output decoded correctly by uudecode.com"
else
	blame "uuencode.cmd output decoded correctly by uudecode.com" "output differs from input"
fi

echo "== uuencode.cmd | uudecode.cmd =="
timeout --foreground $TIMEOUT emu2 uuencode.cmd in.bin testfile > enc.txt 2>/dev/null < /dev/null
timeout --foreground $TIMEOUT emu2 uudecode.cmd -o out.bin enc.txt > out.tmp 2>/dev/null < /dev/null
if cmp -s in.bin out.bin; then
	pass "full CP/M-86 round-trip"
else
	blame "full CP/M-86 round-trip" "output differs from input"
fi

echo "== begin line filename =="
timeout --foreground $TIMEOUT emu2 uuencode.cmd in.bin testfile > enc.txt 2>/dev/null < /dev/null
timeout --foreground $TIMEOUT emu2 uudecode.cmd enc.txt > out.tmp 2>/dev/null < /dev/null
if cmp -s in.bin testfile 2>/dev/null; then
	pass "uudecode.cmd creates file named in begin line"
else
	blame "uudecode.cmd creates file named in begin line" "testfile missing or wrong"
fi

for binary in uudecode.cmd uudecode.com; do
	for body in 'M' '#86)C'; do
		# The first transfer lacks encoded bytes. The second lacks its end line.
		printf 'begin 644 out.bin\n%s\n' "$body" > enc.txt
		cp in.bin out.bin
		timeout --foreground $TIMEOUT emu2 "$binary" enc.txt > out.tmp 2>&1 < /dev/null
		if grep -q 'uudecode:' out.tmp && cmp -s in.bin out.bin; then
			pass "$binary preserves the destination on malformed input ($body)"
		else
			blame "$binary rejects malformed input ($body)" "missing error or destination changed"
		fi
	done
done

# Creating a name with wildcards deletes every file that it matches.
echo "== unsafe begin line filename =="
for binary in uudecode.cmd uudecode.com; do
	for name in '????????.???' 'B:X' '../X' "$(printf '\277\277\277\277\277\277\277\277.\277\277\277')"; do
		rm -rf unsafe
		mkdir unsafe
		echo keep > unsafe/KEEP.TXT
		printf 'begin 644 %s\n#86)C\n`\nend\n' "$name" > unsafe/ENC.TXT
		(cd unsafe && timeout --foreground $TIMEOUT emu2 "../$binary" ENC.TXT > ../out.tmp 2>&1 < /dev/null)
		if grep -q 'use -o' out.tmp && [ "$(ls unsafe | tr '\n' ' ')" = "ENC.TXT KEEP.TXT " ]; then
			pass "$binary refuses $name"
		else
			blame "$binary refuses $name" "missing error or files changed"
		fi
	done
done

# limited <bytes> <command>...: no file can grow past this many bytes.
limited() {
	python3 -c 'import os, resource, signal, sys
size = int(sys.argv[1])
signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
resource.setrlimit(resource.RLIMIT_FSIZE, (size, size))
os.execvp(sys.argv[2], sys.argv[2:])' "$@"
}

# The disk fills during the transfer, or only with its last buffer.
echo "== full disk =="
head -c 3072 /dev/zero > big.bin
timeout --foreground $TIMEOUT emu2 uuencode.cmd big.bin BIG > big.txt 2>/dev/null < /dev/null
for binary in uudecode.cmd uudecode.com; do
	for size in 1024 2304; do
		rm -f BIG big
		limited $size timeout --foreground $TIMEOUT emu2 "$binary" big.txt 2>&1 < /dev/null | cat > out.tmp
		if grep -q 'temporary write failed' out.tmp && [ ! -f BIG ] && [ ! -f big ]; then
			pass "$binary reports a full disk after $size bytes"
		else
			blame "$binary reports a full disk after $size bytes" "no message, or an output file"
		fi
	done
done

echo
if [ $fail -eq 0 ]; then
	echo "all tests passed"
else
	echo "FAILURES"
fi
exit $fail
