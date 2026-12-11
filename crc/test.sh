#!/bin/sh
set -eu
root=$PWD
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
# One complete CP/M record gives both systems identical input bytes.
dd if=/dev/zero of=ZERO.BIN bs=128 count=1 2>/dev/null
for binary in crc.cmd crc.com; do
    timeout --foreground 10 emu2 "$root/$binary" ZERO.BIN >out
    tr -d '\r' <out | grep -Ei '^C2A8FA9D +128 ZERO\.BIN$'
done
