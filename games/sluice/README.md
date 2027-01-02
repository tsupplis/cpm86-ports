# Sluice

A pipe-laying game for CP/M-86. Lay pipes ahead of the water and keep it
running until enough of them are flooded. Twelve levels are included.

![Sluice on VGA, level 1](../../images/sluice.png)

| Command | Display |
| --- | --- |
| `SLUICE` | 320 × 200 in 16 colors on VGA or EGA |
| `SLUICE -C` | 320 × 200 in the four colors of CGA |
| `SLUICE -T` | 80 × 24 color text |
| `SLUICE -M` | 80 × 24 monochrome text |

Without an option the game uses VGA, then EGA, then CGA, then text,
whichever the machine has first. Options may be in lower case.
`SLUICE 7` starts at level 7. `SLUICE -F MINE.LVL` plays the levels in that
file instead of the built-in ones. `SLUICE -S` takes its keys from standard
input, for scripted tests: a dot waits a second, and the pipes always come in
the same order.

| Key | Action |
| --- | --- |
| Cursor keys or W A S D | Move the cursor |
| Space | Lay the next pipe |
| F | Let the water come now, and run fast |
| P | Pause |
| R | Give up this try and lose a life |
| Q | Quit |

## Rules

The queue on the left shows the next five pipes, the next one in the frame.
Pipes cannot be turned. They are dealt from a shuffled bag of sixteen: three
of each straight pipe, two of each bend and two crossings.

- The bar under the board shows the time before the water comes. The water
  then follows the pipes until it meets the edge, a boulder, open ground or
  a pipe that does not connect.
- The level is won if the water flooded as many pipes as the status line
  asks for. If the board has a drain, the water must also end there.
  Otherwise one of three lives is lost.
- A dry pipe can be replaced. That costs 10 points, and nothing can be laid
  for a second. The cursor is red, or magenta on CGA, until then. The score
  of a level does not fall below zero. A wet pipe stays.
- Water crosses a crossing straight on, and may do so once each way.
- A tank is part of the board. It takes three times as long to fill and
  counts as a pipe.

| Event | Points |
| --- | --- |
| A pipe is flooded | 10 |
| A pipe beyond the number asked for | 20 |
| The second way of a crossing is flooded | 50 more |
| A tank is filled | 50 more |
| F, for each whole second the water was early | 5 |

Keys are ignored for a second after a level ends, so that a pipe laid too late
does not dismiss the result. Points stay when a life is lost. Losing the last life resets the score and
the lives, and the level starts again.

## Level files

A level file is plain text and holds any number of levels. Each is a header
line followed by 7 rows of 10 squares. Lines that begin with `;` and empty
lines are allowed between levels.

```
level <pipes 1-99> <seconds 1-99> <pace 1-9> <name, 14 characters shown>
```

The seconds pass before the water comes. Water crosses a pipe in 12 stages,
and the pace is the number of clock ticks (18.2 a second) for each: with 6 a
pipe takes 4 seconds, with 9 it takes 6.

| Symbol | Square | Symbol | Square |
| --- | --- | --- | --- |
| `.` | Ground | `^` `>` `v` `<` | Source, exactly one, and where it runs |
| `#` | Boulder | `X` | Drain, at most one |
| `=` | Tank, open left and right | `H` | Tank, open above and below |

`sluice.lvl` holds the built-in levels and serves as an example.

## Building

Build with `make` using Aztec C 4.3. The build stores `sluice.lvl` in the
EXTRA group of `SLUICE.CMD`, so the program needs no other file.

| File | Responsibility |
| --- | --- |
| `sluice.c` | The rules of one level. Reports the square each tick changed |
| `sllevels.c` | Reads levels from text |
| `sldisp.h` | What the game needs from a display, and the layout they share |
| `slgfx.c`, `slart.c` | The graphics display and its pictures |
| `sltext.c` | The text display |
| `slpanel.c` | Status and message lines |
| `slplay.c` | The session: the order of the levels, cursor, lives and score |
| `slmain.c` | Options, and the choice of levels, display and key source |
| `group.c`, `file.c` | The two sources of the level text, shared from `../common` |
| `keys.c`, `pace.c`, `host.c`, `option.c`, `dice.c`, `tube.c` | Keys, frames, facts about the machine, options, random numbers and video mode, shared from `../common` |

`make test` checks the rules, the level reader and the flow of water through
the pictures on the host. It also plays each level there, with a
player that lays one pipe every three seconds from the queue and has to win
30 games of 40. It then runs the rule test
and the native CMD under three emu2 CP/M profiles. `make test-games-pce` in the
repository root starts the game in PCE on VGA, EGA, CGA and monochrome adapters.
