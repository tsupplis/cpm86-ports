# Apple 1

An Apple 1 emulator for CP/M-86 and Concurrent CP/M-86. It runs the Woz
Monitor and Integer BASIC on a 40 × 24 screen. It started from
[Reinette](https://github.com/ArthurFerreira2/reinette) by Arthur Ferreira.
The 6502 is now 8086 assembler.

    APPLE1 [FILE]

| Key | Action |
| --- | --- |
| Ctrl-R | RESET. Return to the monitor and keep the memory. Stops a file |
| Ctrl-L | CLEAR SCREEN |
| Ctrl-X | Exit |
| Backspace | Rubout. The Apple 1 prints `_` and drops the last character |

## Using it

The monitor shows `\` and waits for a command.

| Command | Effect |
| --- | --- |
| `FF00.FF0F` | Show the bytes from FF00 to FF0F |
| `300: A9 C1` | Store bytes from 0300 on |
| `280R` | Run from 0280 |
| `E000R` | Start BASIC, which shows `>` |
| `E2B3R` | Return to BASIC and keep the program |

BASIC sets aside 4K of memory. `HIMEM=16384` before the program is entered
gives it more. As on the Apple 1, a key pressed during `RUN` stops the program.

## Files

`FILE` replaces the cassette. A line of bytes, such as `0280: A9 C1`, goes
straight to memory. Every other line is typed on the keyboard, so a file can
load a program and start it. Until its end, only the Ctrl keys above work.
Files for the monitor and BASIC listings found elsewhere work as they are. A
line holds at most 255 characters.

| Sample | Content |
| --- | --- |
| `hello.woz` | Machine code that prints a greeting |
| `guess.bas` | A number guessing game |
| `e.bas` | The first 27 digits of e, by David Lee |

## The machine

- RAM fills the address space below FF00, except page D0, which holds the
  keyboard at D010 and D011 and the display at D012. BASIC is in RAM at E000.
- Undocumented opcodes act as `BRK`. There is no cassette interface.
- The display takes characters at full speed, not the original 60 a second.
- Typing keeps up on a 9.5 MHz 8088, where BASIC takes about a second to type
  and accept a 42-character line. At 4.77 MHz it takes two. Measured in PCE.

The 64K that the 6502 sees is the EXTRA group of the CMD file. `pcdev_cmdmod`
adds it after linking, with `basic.rom` and `wozmon.rom` at its start. The
program needs about 110K of free memory.

## Building

    make            # apple1.cmd
    make test       # 6502 functional test and sessions, needs emu2
    make test-pce   # both systems in PCE, needs cpmtools and pce-ibmpc

`make libraries` in the repository root builds PDCurses first. `functest.woz`
is Klaus Dormann's 6502 test.

## Licenses

| Files | License |
| --- | --- |
| Emulator | [MIT](LICENSE.md) |
| `basic.rom`, `wozmon.rom` | [No grant found](LICENSE-rom.md) |
| `functest.woz` | [GPL 3 or later](LICENSE-functest.md) |
| `samples/e.bas` | [CC0 1.0](LICENSE-ebas.md) |
