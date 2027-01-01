# comm

Compare two sorted files line by line, in three columns: lines only in the
first file, lines only in the second, and lines in both.

## Usage

```
comm [-123] [-o file] [-p] file1 file2
```

| Option | Meaning |
| --- | --- |
| `-1` | Leave out the lines only in file1. |
| `-2` | Leave out the lines only in file2. |
| `-3` | Leave out the lines in both. |

The options combine: `-12` prints only the common lines, `-3` only the
differences. Each column starts after one tab for every column printed
before it, so leaving a column out moves the later ones left.

## Examples

```
comm -o report.txt old.txt new.txt
comm -12 -p old.txt new.txt
comm -23 -o gone.txt old.txt new.txt
```

## Notes

Option letters accept either case. `-o file` writes output and disables `-p`
in either order. `-p` pauses every 23 output lines; any key continues and
Ctrl-C quits. `-?` shows help.

Text input accepts LF/CRLF and stops at Ctrl-Z; output uses CRLF. Bare CR-only
files are not supported.

Both files must be sorted in byte order, as `sort` without options leaves
them: capitals before small letters. Files sorted with `sort -f` or `-n`
give wrong columns. A line repeated in both files is common as many times as
the smaller count and extra in the file that has more.

The files are read side by side, one line of each in memory, so their size
is not limited. Lines may contain up to 999 characters; longer lines produce
an error. A final unterminated line receives CRLF.

## Build

`make` builds CP/M-86 `.cmd` and PC-DOS `.com` binaries with Aztec C86 4.2.
`make test` runs emulator checks; `make clean` removes build output.

BSD Unix / DiscoBSD source; BSD 3-Clause.
