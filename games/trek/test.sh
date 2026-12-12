#!/bin/sh
set -eu
out=$(mktemp)
trap 'rm -f "$out"' EXIT
for binary in trek.cmd trek.com; do
    printf '1\r\n1\r\n1\r\n0.1\r\n0\r\n?\r\n\032' | timeout --foreground 10 emu2 "$binary" >"$out"
    grep -aq 'Warp must be between' "$out"
    grep -aq 'Working' "$out"
    grep -aq 'Command?' "$out"
    grep -aq '6= ' "$out"
done
for binary in testtrek.cmd testtrek.com; do
    timeout --foreground 10 emu2 "$binary" >"$out"
    grep -aq 'Mission checks passed' "$out"
done
