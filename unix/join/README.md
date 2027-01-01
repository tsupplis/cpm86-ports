# join

Join the lines of two sorted files that have the same key field: one output
line for each pair of lines with equal keys.

## Usage

```
join [-a[1|2]] [-e text] [-j[1|2] n] [-f list] [-tX] [-o file] [-p] file1 file2
```

| Option | Meaning |
| --- | --- |
| `-a1` `-a2` `-a` | Also print the lines of file1, of file2, or of both that have no partner. |
| `-j n` | The key is field n of both files. `-j1 n` and `-j2 n` set one file. Default 1. |
| `-f list` | Print these fields only: `file.field` entries joined by commas, as `1.2,2.3`. |
| `-e text` | With `-f`, print text in place of an empty or missing field. |
| `-tX` | Use X as the field separator, in the input and the output. |

Without `-f` a line holds the key, the other fields of the file1 line and
the other fields of the file2 line.

## Examples

```
join -o report.txt names.txt phones.txt
join -t: -j1 2 -j2 1 -f 1.1,2.3 -o out.txt orders.txt clients.txt
join -a1 -e - -f 1.1,1.2,2.2 -p stock.txt prices.txt
```

## Notes

Option letters accept either case. `-o file` writes output and disables `-p`
in either order. `-p` pauses every 23 output lines; any key continues and
Ctrl-C quits. `-?` shows help. Unix `join -o list` is `-f list` here, and
`-` is not a file name.

Text input accepts LF/CRLF and stops at Ctrl-Z; output uses CRLF. Bare CR-only
files are not supported.

Fields are separated by runs of blanks and tabs, leading blanks are ignored,
and output fields are separated by one space. With `-tX` every X separates,
so two in a row hold an empty field. Separators follow the `%` case
convention of `sort`: `-tA` selects `a`, `-t%A` selects `A`, and `-t\%`
selects `%`, on both CP/M-86 and DOS. CP/M-86 passes the `-e` text in
capitals.

Both files must be sorted on their key field in byte order, capitals before
small letters: `sort` for a first-field key, `sort +1 -2` for the second
field, with the same `-tX`. Keys sorted with `sort -f` or `-n` lose pairs;
the order is not checked.

When a key repeats, each of its lines in file1 meets each of its lines in
file2: two lines and three lines give six. The group of file2 is read again
from disk for each further line of file1, so neither the files nor the
groups are limited in size; only one line of each file is in memory.

Lines may contain up to 999 characters and 20 fields, and a list 40
entries; more is an error. A final unterminated line receives CRLF. `-o`
must not name an input file.

## Build

`make` builds CP/M-86 `.cmd` and PC-DOS `.com` binaries with Aztec C86 4.2.
`make test` runs emulator checks; `make clean` removes build output.

BSD Unix / DiscoBSD source; BSD 3-Clause.
