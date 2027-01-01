# Rubble

A game for CP/M-86 drawn in lines. A ship drifts in a field of rocks and
breaks them up: a large rock splits into two medium ones, a medium one into
two small ones. When the field is empty a larger wave arrives.

![Rubble on VGA](../../images/rubble.png)

| Command | Display |
| --- | --- |
| `RUBBLE` | 640 × 350 in 16 colors on VGA or EGA |
| `RUBBLE -L` | 640 × 200 in 16 colors |
| `RUBBLE -LL` | 320 × 200 in 16 colors |
| `RUBBLE -C` | 320 × 200 in the four colors of CGA |

Without an option the game uses VGA, then EGA, then CGA, whichever the
machine has first, and 720 × 348 on a Hercules card. The ship and the rocks
take the same share of the screen in every mode. There is no text display.
An option may be in lower case.

| Key | Action |
| --- | --- |
| A, D or cursor left, right | Start turning; the opposite key stops the turn |
| W or cursor up | Fire the engine for a second |
| S, cursor down or Space | Shoot |
| X | Jump to a random place |
| Q | Quit |

A console reports key presses, not releases, and not every keyboard repeats
a held key, so a turn goes on until the opposite key and each press of the
engine key burns for a second.

## Rules

The game runs at 18 frames a second. Space wraps around at its edges.

- A large rock scores 20, a medium one 50 and a small one 100.
- Four shots can fly at once. A shot lasts 14 frames.
- A rock that touches the ship wrecks it. The next of the three ships
  appears in the middle once no rock is near.
- Every 5000 points bring another ship.
- A wave has one large rock more than the last, up to six.
- After the last ship the shoot key starts a new game.

## Files

| File | Purpose |
| --- | --- |
| `rubble.c` | The rules of the game, frame by frame |
| `rbview.c` | Draws rocks, shots, the ship and the status line |
| `rbctl.c` | Key presses to controls |
| `rbmain.c` | The options and the game loop |
| `sketch.c`, `wrap.c`, `tube.c`, `pace.c`, `sine.c`, `part.c`, `dice.c`, `keys.c`, `lever.c`, `option.c`, `host.c` | Shared from `../common`: the picture of lines, lines that wrap, the graphics mode, the pace, sines, rounding shifts, random numbers, keys, controls that last, options and facts about the machine |

`make test` checks the rules and the controls on the host, runs the same
rule checks as a CMD under emu2, where an `int` has 16 bits, and checks the
options of the native CMD under three emu2 CP/M profiles.
`make test-games-pce` in the repository root plays the game in PCE on VGA,
EGA and CGA adapters and starts it on a Hercules card.
