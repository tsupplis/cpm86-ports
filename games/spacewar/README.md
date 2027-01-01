# Spacewar

A port of Spacewar! 3.1 (24 September 1962), the two-player game of the
PDP-1, to CP/M-86. Two ships, the needle and the wedge, circle a star and
shoot torpedoes at each other. The rules, constants, ship outlines and
background stars come from the original listing.

![Spacewar on VGA](../../images/spacewar.png)

| Command | Display |
| --- | --- |
| `SPACEWAR` | 640 × 350 in 16 colors on VGA or EGA |
| `SPACEWAR -L` | 640 × 200 in 16 colors on VGA or EGA |
| `SPACEWAR -LL` | 320 × 200 in 16 colors on VGA or EGA |
| `SPACEWAR -C` | 320 × 200 in the four colors of CGA |

Without an option the game uses the first of these the machine has, and
720 × 348 on a Hercules card. The lower resolutions draw faster. There is
no text display. The two numbers in the top corners are the scores.
`SPACEWAR -W 25` turns on sense switches 2 and 5 of the PDP-1 console.
Options may be in lower case.

| Control | Needle | Wedge |
| --- | --- | --- |
| Turn left, turn right | A, D or the cursor keys | J, L |
| Thrust | W or cursor up | I |
| Fire a torpedo | S or cursor down | K |
| Hyperspace | X | M |

Q quits. A console reports key presses, not releases, and not every
keyboard repeats a held key, so the controls last:

- A turn key starts the turn. The opposite key stops it, and pressed once
  more turns the other way.
- The thrust key fires the engine for 2 seconds. Press it again to go on.
- The fire key launches one torpedo and the hyperspace key jumps once. As
  on the PDP-1, a press while the tube reloads or hyperspace recharges is
  lost: press again.

## Rules

- Each ship has 32 torpedoes, fuel for about a minute of thrust and 8
  hyperspace jumps. A torpedo flies for 96 frames; the tube reloads in 16.
- Anything that touches anything else explodes: ships and torpedoes alike.
- The star pulls the ships, not the torpedoes. A ship that reaches it is
  thrown to the corner of space with no speed.
- Space wraps around at its edges.
- Hyperspace takes a ship away for 32 frames and brings it back anywhere,
  at any speed and heading. For 64 more frames it is a dot that cannot
  steer, fire or be hit, and hyperspace recharges for 128 frames. The first return fails one time in eight, the
  second two in eight, and the eighth always.
- The round ends 192 frames after a ship is lost or after both ran out of
  torpedoes. Every ship still flying scores a point; a ship in hyperspace
  counts as lost while it is away.

| Switch | Effect |
| --- | --- |
| 1 | Angular momentum: a turn key speeds the spin up for as long as its turn is on, and the ship keeps the spin |
| 2 | Light star: a quarter of the gravity |
| 4 | No background stars |
| 5 | The star destroys a ship that reaches it |
| 6 | No star and no gravity |

## Differences from the PDP-1

- A frame lasts one tick of the PC clock, 18.2 a second. A machine that
  cannot draw that fast skips pictures, not frames of the game.
- The ships are drawn with lines through the points of the original
  outlines, at three times the original size so that 200 lines can show
  them. They collide at the original size: a torpedo has to hit the body.
- A full turn has 65536 angle units instead of 102944, and the sine comes
  from a table.
- An explosion shows a quarter of the original's dots.
- Torpedo "space warpage", which the listing sets to zero, is left out.
- The game does not stop after a number of rounds.

## Files

| File | Purpose |
| --- | --- |
| `spacewar.c` | The rules of the game, frame by frame |
| `swshape.c` | Decodes the ship outlines of the original |
| `swsky.c` | The star catalogue of the original |
| `swview.c` | Draws ships, torpedoes, explosions and the star |
| `swstars.c` | Draws the slowly passing background |
| `swscreen.c` | The graphics mode and the square of space on it |
| `swctl.c` | Key presses to controls |
| `sketch.c`, `wrap.c`, `tube.c`, `pace.c`, `sine.c`, `part.c`, `dice.c`, `keys.c`, `lever.c`, `option.c`, `host.c` | Shared from `../common`: the picture of lines, lines that wrap, the graphics mode, the pace, sines, rounding shifts, random numbers, keys, controls that last, options and facts about the machine |
| `swmain.c` | Options and the game loop |

`make test` checks the rules, the outlines, the controls, the wrapping at
the edges of the screen and the shared picture of lines and controls on the
host, with expected values worked out from the listing. It runs the rule
checks again as a CMD under emu2, where an `int` has 16 bits, and checks
the options of the native CMD under three emu2 CP/M profiles.
`make test-games-pce` in the repository root plays the game in PCE on VGA,
EGA and CGA adapters and starts it on a Hercules card.
