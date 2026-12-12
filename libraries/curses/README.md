# PDCurses 3.9 for CP/M-86

An 80-column, 24-row monochrome curses library for IBM PC compatibles. The last physical screen row is reserved for systems with a status line. The narrow-character backend displays IBM PC text, maps ACS borders and junctions to CP437, and supports reverse video. It has no mouse, clipboard, color or runtime resizing.

## Build and link

Run `make` here with the Aztec C 4.3 tools on PATH. The build uses speed optimization and squeezes each object. It produces `pdcurses.lib` and three CP/M commands. Programs include `curses.h`, and panel users also include `panel.h`.

```sh
aztec43_acc -target=cpm86 -Ospeed -squeeze -I. -o hello.cmd hello.c pdcurses.lib pdcurses.lib
```

The Aztec linker reads libraries in order. The second pass resolves circular references between core modules. Applications that call `scanw` also need `-mfloat=auto -lm` for the upstream numeric scanner.

## Demos

| Command | What to try |
| --- | --- |
| `SMOKE` | Press the arrows, Home, End, PgUp and PgDn to see the decoded key beside a CP437 frame and junction sample. Q exits. |
| `FIREWORK` | Watch the animated bursts. Any key exits after the current burst. |
| `PTEST` | Press Space to step through overlapping, hiding and moving panels. Q exits. |

From the ports repository root, `make test-curses-pce` runs the demos and a test-only API regression command in disposable PCE guests. The API checks cover startup under memory pressure, window and pad bounds, independent copies, screen dump/restore, long formatted output, and timer delays. The distribution packages them with the library and public headers on `ports6.img`.

## Console and keyboard

Display updates use BDOS direct console output and VT52 positioning. Direct output preserves pending keystrokes while a screen is being painted. CP/M-86 and DOS Plus use IBM BIOS keyboard scan codes. Concurrent CP/M and Concurrent DOS use the process's logical console and temporarily disable function-key expansion. Call `keypad(stdscr, TRUE)` to receive curses navigation codes and `endwin()` to restore shell console mode.

The portable core lives in `pdcurses/`, with the IBM PC backend in `cpm86/`. The library and selected demos are public domain. Upstream notices remain in the sources. The software is provided as is, without warranty. [Upstream PDCurses](https://pdcurses.org) · [API manual](docs/MANUAL.md)
