#!/bin/sh
set -eu
out=$(mktemp)
trap 'rm -f "$out"' EXIT
for binary in trek.cmd trek.com; do
    printf '1\r\n?\r\n\032' | timeout 10 emu2 "$binary" >"$out"
    grep -aq 'Working' "$out"
    grep -aq 'Command?' "$out"
    grep -aq '6= ' "$out"
done
