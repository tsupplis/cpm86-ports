# PDCurses 3.9 for CP/M-86

An 80-column, 24-row monochrome curses library for IBM PC compatibles. The last physical screen row is reserved for systems with a status line. The narrow-character backend displays IBM PC text, maps ACS borders and junctions to CP437, and supports reverse video. It has no mouse, clipboard, color or runtime resizing.

## Build and link

Run `make` here with the Aztec C 4.3 tools on PATH. The build uses speed optimization and squeezes each object. `make -j8` shortens it, since the library has about 300 objects. It produces `pdcurses.lib` and three CP/M commands. Programs include `curses.h`, and panel users also include `panel.h`.

```sh
aztec43_acc -target=cpm86 -Ospeed -squeeze -I. -o hello.cmd hello.c pdcurses.lib pdcurses.lib
```

The Aztec linker reads libraries in order. The second pass resolves circular references between core modules.

The linker takes whole objects, so the build cuts each source into link units at its `/* link unit */` lines ([units.awk](units.awk)) and compiles them separately. A program then carries only the functions it uses. Start a unit at each function, and keep functions that share a `static` in one unit. `slk_init()` connects the soft labels, so programs without them do not link them.

A `chtype` has 16 bits: 8 for the character and 8 for its attributes. There are no color bits, and `COLOR_PAIR()` gives 0. Recompile programs built with the earlier 32-bit `chtype`. Window and screen files that they wrote are refused.

Applications that call `scanw` also need `-mfloat=auto -lm` for the upstream numeric scanner.

## Demos

| Command | What to try |
| --- | --- |
| `SMOKE` | Press the arrows, Home, End, PgUp and PgDn to see the decoded key beside a CP437 frame and junction sample. Q exits. |
| `FIREWORK` | Watch the animated bursts. Any key exits after the current burst. |
| `PTEST` | Press Space to step through overlapping, hiding and moving panels. Q exits. |

`make test` runs the API checks under emu2. From the ports repository root, `make test-curses-pce` runs the demos and a test-only API regression command in disposable PCE guests. The API checks cover startup under memory pressure, window and pad bounds, independent copies, screen dump/restore, long formatted output, strings against single characters, soft labels, and timer delays. `make test` also limits the code size of a minimal program. The distribution packages them with the library and public headers on `libs-1.img`.

## Console and keyboard

Display updates use BDOS direct console output and VT52 positioning. Direct output preserves pending keystrokes while a screen is being painted. CP/M-86 and DOS Plus use IBM BIOS keyboard scan codes. F1 to F10, Ins and Del are ignored on every system. Concurrent CP/M and Concurrent DOS use the process's logical console and temporarily disable function-key expansion. Call `keypad(stdscr, TRUE)` to receive curses navigation codes and `endwin()` to restore shell console mode.

The portable core lives in `pdcurses/`, with the IBM PC backend in `cpm86/`. The library and selected demos are public domain. Upstream notices remain in the sources. The software is provided as is, without warranty. [Upstream PDCurses](https://pdcurses.org) · [API manual](docs/MANUAL.md)
