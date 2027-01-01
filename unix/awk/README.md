# awk

Scan text files for patterns and act on the records that match: select
fields, compute totals, print reports. The program is a file of awk
statements in the language of Unix Seventh Edition.

## Usage

```
awk [-o file] [-p] program [file ...]
```

`program` is a text file; there is no program on the command line, which
CP/M-86 would put in capitals. With no input file, read the console; a
program of `BEGIN` alone reads nothing. Set the field separator in the program: `BEGIN { FS = ":" }`.

## Examples

```
awk -o report.txt totals.awk sales.txt
awk -p list.awk jan.txt feb.txt
```

`totals.awk`, for lines such as `east apples 12 1.50`:

```
# quantity and value by region
$3 > 0 { qty[$1] += $3; value[$1] += $3 * $4 }
END {
	for (r in qty) printf "%-8s %5d %9.2f\n", r, qty[r], value[r]
	print NR, "lines"
}
```

## Language

| Part | Supported |
| --- | --- |
| Patterns | `BEGIN`, `END`, `/regexp/`, comparisons, `~` and `!~`, `&&` `\|\|` `!`, ranges `first, last` |
| Statements | `print`, `printf`, `if else`, `while`, `for (;;)`, `for (k in array)`, `next`, `exit [status]`, `break`, `continue`, `getline` |
| Expressions | `+ - * / %`, `++ --`, `= += -= *= /= %=`, concatenation, `$n`, `$(expr)`, `array[key]` |
| Functions | `length`, `substr`, `index`, `split`, `sprintf`, `int`, `sqrt`, `exp`, `log` |
| Variables | `NR`, `NF`, `FS`, `OFS`, `RS`, `ORS`, `OFMT`, `FILENAME` |
| Regular expressions | characters, `.`, `[a-z]`, `[^a-z]`, `*`, `+`, `?`, `\|`, `()`, `^` and `$` at the ends, `\n` `\t` `\ddd`; ASCII only |
| Output | `print > "file"`, `print >> "file"`, the same for `printf`; five such files at once |

`RS = ""` reads records separated by empty lines. `printf` takes `%d %o %x
%c %s %e %f %g` with width and precision.

Absent, as in the Seventh Edition: functions, `delete`, `do`, `?:`, `^`,
`a[i,j]`, `getline` from a file, pipes, `system`, `close`, `sub`, `gsub`,
`match`, `tolower`, a string as a regular expression, and assignment to
`$0`. A name that is not a keyword is a variable, so `delete x` is not an
error: it joins two variables.

It differs from a current awk in four more ways. A string counts as a
number only when all of it is one: `"3x" + 1` is 1. `exit` in `BEGIN` ends
the program without running `END`. After `getline` meets the end of the
input `$0` is empty. The order of `for (k in array)` is its own.

## Notes

Option letters accept either case. `-o file` writes output and disables `-p`
in either order; the file is created only when the program has no syntax
error. `-p` pauses every 23 output lines; any key continues and Ctrl-C
quits. `-?` shows help. There are no `-f`, `-F` and `var=value` arguments.

Text input and the program accept LF/CRLF and stop at Ctrl-Z; output uses
CRLF. Bare CR-only files are not supported. File names inside a program
follow the system's rules: `print > "b:out.txt"`.

The exit status is 0, the value of `exit`, or 2 for a wrong command line,
a syntax error or an error while running. Errors name the program line
or the record number. Output printed before a run-time error is kept.

### Limits

| What | Limit |
| --- | --- |
| Record | 1023 characters |
| Fields in a record | 99 |
| Line made by one `printf` or `sprintf` | 1023 characters, with 330 free before each number |
| Name, string constant, character class | 150 characters |
| Memory for the program, variables and arrays | about 45 KiB, shared with the stack |

Input files are read one record at a time and may be of any size. The
memory holds about 1440 array elements that are numbers, or 530 that are
40-character strings; then awk stops with `awk: out of memory`.

### Numbers

Numbers are 64-bit floating point computed in software; an 8087 is not
needed and not used. Whole numbers are exact up to 2^53 and print in full
below 10^15; other numbers print with `OFMT`, six significant digits by
default. `printf` rounds a tie away from zero: `%.0f` of 0.5 is 1, where a
current awk prints 0.

### Size

Measured on the shipped `awk.cmd`: 44704 bytes on disk, 34112 bytes of
code, and a data segment of 36752 to 65536 bytes, of which 20354 are fixed.
The whole program needs 69 to 97 KiB of memory.

`-squeeze` is the build option. On a 5000-line grouped total under emu2,
`-Osize -squeeze` gave 635 fewer bytes of code and about 6% more run time;
`-Ospeed` without squeeze gave 898 more bytes and the same time within 2%.
These host times compare builds only; they are not times on an 8088.

## Source

The Seventh Edition awk as kept in DiscoBSD `usr.bin/awk`, 3173 lines. It
was chosen over the One True Awk, the later dialect with functions and
`gsub`, because its code and tables fit the small memory model; the One
True Awk was not built or measured here.

Changes from the DiscoBSD source:

- `lex.c` is written by hand after the rules of `awk.lx.l`. The scanner
  that this repository's `LEX.CMD` generates from `awk.lx.l` needs about
  3.9 KiB more data.
- `gram.c` and `token.h` are generated from `gram.y` by this repository's
  `YACC.CMD` and checked in. `make regen YACC_CMD=path/to/yacc.cmd`
  rebuilds them under emu2.
- The table from node type to function is built when awk starts, in place
  of the generated `proctab.c`.
- Removed: the program on the command line, `-F`, `var=value`, pipes, the
  `-S` and `-R` saved state, debug output.
- A record holds 1023 characters, where the source allowed 2559, to leave
  more memory for arrays.
- Records, rebuilt records and `printf` lines are checked against their
  buffers before they are written to them.

## Build

`make` builds the CP/M-86 `awk.cmd` with Aztec C86 4.2. There is no DOS
`.com`: code, data and heap do not fit its single 64 KiB segment.
`make test` also builds a DOS 2 `awk2.exe` to check exit statuses, and
compares results with the host's `awk`; `make clean` removes build output.

Unix Seventh Edition / DiscoBSD source; BSD 3-Clause.
