# Cut a library source into its link units, because the Aztec linker takes or
# leaves a whole object. A "link unit" comment line starts each one. The lines
# above the first go into all of them, without the manual text, so they must not
# define anything. Unit N of name.c is written to DIR/nameNN.c, and its name is
# printed.
function fail(reason) {
    print FILENAME ":" FNR ": " reason > "/dev/stderr"
    exit failed = 1
}
function open_unit() {
    out = sprintf("%s%02d", substr(base, 1, 6), ++count)
    print out
    out = dir "/" out ".c"
    printf "%s", shared > out
    printf "#line %d \"%s\"\n", FNR + 1, FILENAME > out
}
NR == 1 { base = FILENAME; sub(/.*\//, "", base); sub(/\.c$/, "", base) }
/^\/\*man-start/ { manual = 1 }
/^\/\* link unit \*\/$/ { if (count) close(out); open_unit(); next }
count { print > out }
!count && !manual && /^[A-Za-z]/ && !/^(extern|typedef|enum|struct) / {
    fail("definition above the first link unit")
}
!count && !manual { shared = shared $0 "\n" }
/^\*\*man-end/ { manual = 0 }
END { if (!count && !failed) fail("no link unit") }
