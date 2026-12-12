#!/bin/sh
set -eu

# Assert the guest's completion message as well as the emulator exit status.
check() {
    output=$(emu2 "$1")
    printf '%s\n' "$output"
    printf '%s\n' "$output" | tr -d '\r' | grep -Fxq "$2"
}

check redemo.cmd 'DISK12 matches'
check retest.cmd 'REGEXP tests passed'
check redemo.com 'DISK12 matches'
check retest.com 'REGEXP tests passed'
