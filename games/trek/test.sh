#!/bin/sh
set -eu
out=$(mktemp)
trap 'rm -f "$out"' EXIT
# emu2 has no display adapter: the CP/M-86 build runs on its terminal screen.
for binary in "trek.cmd -t" trek.com; do
    printf '1\r\n1\r\n1\r\n0.1\r\n0\r\n?\r\n\032' | timeout --foreground 10 emu2 $binary >"$out"
    grep -aq 'Warp must be between' "$out"
    grep -aq 'Working' "$out"
    grep -aq 'Command?' "$out"
    grep -aq '6= ' "$out"
done
timeout --foreground 10 emu2 trek.cmd -x >"$out" || true
grep -aq 'Usage: TREK \[-c|-t\]' "$out"
for binary in testtrek.cmd testtrek.com; do
    timeout --foreground 10 emu2 "$binary" >"$out"
    grep -aq 'Mission checks passed' "$out"
done
