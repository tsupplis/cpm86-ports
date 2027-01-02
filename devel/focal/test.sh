#!/bin/sh
# Regression tests for CP/M-86 and DOS Focal ports.

cd "$(dirname "$0")" || exit 1

LC_ALL=C
export LC_ALL

TIMEOUT=10
TARGETS="focal.cmd focal.com"
fail=0

for binary in $TARGETS; do
	if [ ! -f "$binary" ]; then
		echo "$binary missing, run make first" >&2
		exit 1
	fi
done

trap 'rm -f out.tmp err.tmp prog.foc saved.foc' EXIT INT TERM

pass() {
	printf 'PASS  %-9s %s\n' "$1" "$2"
}

blame() {
	printf 'FAIL  %-9s %s\n' "$1" "$2"
	printf '        expected: %s\n' "$3"
	printf '        got:      %s\n' "$4"
	fail=1
}

# run_input <binary> <input-string> [args...]
run_input() {
	binary=$1
	input=$2
	shift 2
	printf '%s\nq\n' "$input" | timeout --foreground $TIMEOUT emu2 "$binary" "$@" > out.tmp 2> err.tmp
	out=$(tr -d '\r' < out.tmp)
}

# check_eval <desc> <focal-command> <expected-output-substring>
check_eval() {
	desc=$1
	cmd=$2
	expected=$3
	for binary in $TARGETS; do
		run_input "$binary" "$cmd"
		if printf '%s\n' "$out" | grep -qF "$expected"; then
			pass "$binary" "$desc"
		else
			blame "$binary" "$desc" "$expected" "$out"
		fi
	done
}

# check_run <desc> <script-file> <flag> <expected-output-substring>
check_run() {
	desc=$1
	file=$2
	flag=$3
	expected=$4
	for binary in $TARGETS; do
		run_input "$binary" "" "$file" "$flag"
		if printf '%s\n' "$out" | grep -qF "$expected"; then
			pass "$binary" "$desc"
		else
			blame "$binary" "$desc" "$expected" "$out"
		fi
	done
}

# check_load_only <desc> <script-file> <expected-line-substring>
check_load_only() {
	desc=$1
	file=$2
	expected=$3
	for binary in $TARGETS; do
		run_input "$binary" "write 10" "$file"
		if printf '%s\n' "$out" | grep -qF "$expected"; then
			pass "$binary" "$desc"
		else
			blame "$binary" "$desc" "$expected" "$out"
		fi
	done
}

# check_all <desc> <input-string> <expected-output> [args...]
# Compare everything printed, without prompts and empty lines.
check_all() {
	desc=$1
	input=$2
	expected=$3
	shift 3
	for binary in $TARGETS; do
		run_input "$binary" "$input" "$@"
		out=$(printf '%s\n' "$out" | sed 's/^\**//' | grep -v '^ *$')
		if [ "$out" = "$expected" ]; then
			pass "$binary" "$desc"
		else
			blame "$binary" "$desc" "$expected" "$(printf '%s\n' "$out" | head -8)"
		fi
	done
}

echo "== immediate arithmetic and builtins =="
check_eval 'basic arithmetic' 'type 2+3*4, !' '14.0000'
check_eval 'square root' 'type fsqt(144), !' '12.0000'
check_eval 'sine function' 'type fsin(0), !' '0.0000'
check_eval 'absolute value' 'type fabs(-42), !' '42.0000'
check_eval 'integer truncation' 'type fitr(3.99), !' '3.0000'

echo "== program loops and logic =="
cat > prog.foc <<'EOF'
01.10 set s = 0
01.20 for i = 1, 10; set s = s + i
01.30 type "sum=", s, !
01.40 quit
EOF

check_eval 'inline loop execution' "$(printf '01.10 set s=0\n01.20 for i=1,5; set s=s+i\n01.30 type s, !\ndo 1')" '15.0000'

echo "== command line file loading and execution =="
check_load_only 'load without run stays at prompt' 'queens.foc' '10.10 c main'
check_run 'run with [R]' 'sieve.foc' '[R]' 'Number of primes in 2..1000 is 168'
check_run 'run with [R'  'sieve.foc' '[R'  'Number of primes in 2..1000 is 168'
check_run 'run with [r]' 'sieve.foc' '[r]' 'Number of primes in 2..1000 is 168'
check_run 'run with [r'  'sieve.foc' '[r'  'Number of primes in 2..1000 is 168'
check_run 'run with /R'  'sieve.foc' '/R'  'Number of primes in 2..1000 is 168'
check_run 'run with /r'  'sieve.foc' '/r'  'Number of primes in 2..1000 is 168'
check_run 'queens puzzle [R]' 'queens.foc' '[R]' 'Total 92 answers'

alive='type "alive", !'
echo "== program files =="
check_all 'missing file returns to the prompt' "$alive" "$(printf 'Cannot open!\n ^\nalive')" nosuch.foc
printf 'type 1\n' > prog.foc
check_all 'direct line in a file is rejected' "$alive" "$(printf 'Direct line in call!\ntype 1\n  ^\nalive')" prog.foc

# The saved file has the line ends of the system that wrote it.
rm -f saved.foc
check_all 'saved program runs again' "$(printf '01.10 type "saved ok", !\nlibrary save saved.foc\nerase all\nlibrary call saved.foc\ngoto')" 'saved ok'
printf '01.10 type "crlf ok", !\r\n01.20 quit\r\n\032\032\032' > prog.foc
check_all 'CR LF lines and Ctrl-Z padding' "$alive" "$(printf 'crlf ok\nalive')" prog.foc '[R]'
printf '01.10 type "no newline", !' > prog.foc
check_all 'last line without a newline' "$alive" "$(printf 'no newline\nalive')" prog.foc '[R]'
{ printf '01.10 c '; printf '%0400d' 0; printf '\n'; } > prog.foc
check_eval 'overlong line is rejected' 'library call prog.foc' 'Line too long!'
{ printf '01.10 c '; printf '%0119d' 0; printf '\n01.20 type "after 127", !\n'; } > prog.foc
check_all 'longest line is accepted' "$alive" "$(printf 'after 127\nalive')" prog.foc '[R]'
printf '01.10 type "loaded", !\n' > prog.foc
check_all 'call in a program loads and returns to the prompt' "$(printf '05.10 do 6\n05.20 type "stale", !\n06.10 library call prog.foc\n06.20 type "stale", !\ngoto\nwrite\ngoto')" "$(printf '01.10 type "loaded", !\nloaded')"

echo "== erase =="
check_all 'erase keeps the built-in functions' "$(printf 'erase\ntype fsqt(144), !')" '  12.0000'
# o(18) is in chain 255, the last one.
check_eval 'erase clears the last symbol chain' "$(printf 'set o(18)=1\nerase\ntype o(18), !')" 'Undefined variable!'
check_all 'erase keeps the variables of active loops' 'for i=1,2; for j=1,2; erase; type i, j, !' "$(printf '   1.0000   1.0000\n   1.0000   2.0000\n   2.0000   1.0000\n   2.0000   2.0000')"
check_eval 'erase clears ordinary variables' "$(printf 'set a=1\nerase\ntype a, !')" 'Undefined variable!'

echo "== loops, lines and random numbers =="
check_all 'nested loops in a direct command' 'for i=1,2; for j=1,2; type i, j, !' "$(printf '   1.0000   1.0000\n   1.0000   2.0000\n   2.0000   1.0000\n   2.0000   2.0000')"
check_all 'nested loops in a program' "$(printf '01.10 for i=1,2; for j=1,2; type i, j, !\n01.20 type "next", !\ngoto')" "$(printf '   1.0000   1.0000\n   1.0000   2.0000\n   2.0000   1.0000\n   2.0000   2.0000\nnext')"
check_all 'loop variable is reused after goto' "$(printf '01.10 for i=1,10; if (3-i) 1.20\n01.20 for i=1,2; type "again", i, !\ngoto')" "$(printf 'again   1.0000\nagain   2.0000')"
check_all 'write rejects a missing line' "$(printf '01.10 type 1\n02.50 type 2\nwrite 1.50')" "$(printf 'Line not found!\nwrite 1.50\n           ^')"
check_all 'random number is in range' 'set x=fran(0); if (x) 9.1; if (x-1) 9.2; type "high", !' "$(printf 'Bad line number!\nset x=fran(0); if (x) 9.1; if (x-1) 9.2; type "high", !\n                                        ^')"

echo
if [ $fail -eq 0 ]; then
	echo "all tests passed"
else
	echo "FAILURES"
fi
exit $fail
