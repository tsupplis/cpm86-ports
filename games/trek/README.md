# StarTrek

CP/M-86 port of the classic 1970s text Star Trek game.

## Screens

On CP/M-86, `TREK` opens a graphics screen: the sector as a grid of icons,
the ship's gauges, the galactic records as a map and five lines of messages.
It uses VGA, then EGA, then CGA, whichever the machine has first, all at
320 × 200, and 720 × 348 on a Hercules card. Without a graphics display it
plays on the terminal, as the DOS build always does.

| Command | Screen |
| --- | --- |
| `TREK` | Graphics, or the terminal where there is none |
| `TREK -c` | Graphics in the four colors of CGA |
| `TREK -t` | The terminal |

The rules and the commands are the same on both. On the graphics screen:

- The galaxy map shows each known quadrant with a pip for each Klingon, up
  to four, and a block for a starbase. The current quadrant is outlined.
  The long range scan adds to it and prints its table; command 6 prints
  none, since the map is the galactic record.
- A torpedo leaves a track of dots across the sector.
- The gauges stay when the short range sensors are out; the sector goes
  blank and a torpedo leaves no track.
- The messages fill five lines and then start again at the top. If some
  are still unread, `-- more --` waits for a key first; Esc there shows the
  rest without waiting. Esc at a prompt leaves it; at the command prompt it
  ends the game.

## Goal

Destroy all Klingon battle cruisers before the stardate deadline runs out.

## Setup

Enter anything as a random seed when prompted: the same characters give the
same galaxy. The galaxy is an 8×8 grid
of quadrants, each subdivided into an 8×8 sector grid.

## Commands

| # | Command           | Description                                      |
|---|-------------------|--------------------------------------------------|
| 1 | Warp              | Navigate to another sector or quadrant           |
| 2 | Short range scan  | Redisplay the current sector map                 |
| 3 | Long range scan   | Show klingon/base/star counts in adjacent quadrants |
| 4 | Phasers           | Fire energy beams at all Klingons in sector      |
| 5 | Torpedo           | Fire a photon torpedo along a course             |
| 6 | Galactic records  | Show the known galaxy map                        |

Enter `?` or any non-number to list commands.

## Navigation

Course is a number **1–8.9** mapping to compass headings:

```
        8 / 1
       7     2
       6     3
        5 \ 4
```

Warp factor **0.125–12**. Warp > 0.2 requires undamaged warp engines.

A move costs `2 × n − 0.5` energy units, where `n` is `warp × 8` without
its fraction: the sectors travelled. A course that leaves the galaxy ends in
a quadrant picked at random.

## Sector map

| Terminal character | Code | Meaning |
| --- | --- | --- |
| `.` | | Empty space |
| `Φ` | E8 | Enterprise (you) |
| `╪` | D8 | Klingon |
| `⌂` | 7F | Starbase |
| `*` | | Star |

The characters are those of the IBM PC set. The sector map and the status
display below are those of the terminal.

## Status display (right of sector map)

| Field              | Meaning                          |
|--------------------|----------------------------------|
| Years              | Time remaining                   |
| Stardate           | Current stardate                  |
| Condition          | GREEN / YELLOW / RED / DOCKED    |
| Quadrant           | Current quadrant (row-col, 1-8)  |
| Sector             | Position within quadrant (row-col) |
| Energy             | Available energy units           |
| Photon torpedoes   | Remaining torpedo count          |
| Klingons left      | Galaxy-wide total                |

Quantities are shown to the nearest whole number.

**Condition** RED = Klingons present · YELLOW = energy < 10% · DOCKED = adjacent to starbase (repairs and resupply).

## Tips

- Dock at a starbase (move adjacent) to restore energy, torpedoes, and repair all damage.
- Phasers divide the energy by the number of Klingons still alive in the quadrant when each is hit, so the ones hit after a kill take a larger share; hit strength falls off with distance.
- Torpedoes travel in a straight line and can destroy stars and starbases — be careful.
- Space storms occur randomly during warp and may damage or repair a subsystem.
- Damaged warp engines cap speed at 0.2; other damaged systems disable their command.

## Files

| File | Purpose |
| --- | --- |
| `trek.c` | The game: rules and commands, on the screen it is given |
| `trek.h` | The sector map, the scene a screen shows and what the game needs from a screen |
| `trkterm.c`, `trkterm.h` | The terminal screen |
| `trkview.c`, `trkview.h` | The graphics screen of the CP/M-86 build |
| `trkmsg.c`, `trkmsg.h` | Its message area: wrapping and paging |
| `trkmain.c` | Options and the choice of the screen |
| `board.c`, `tube.c`, `pace.c`, `host.c`, `option.c` | Shared from `../common`: the 320 × 200 layout on every display, the graphics mode, the pace, facts about the machine and options |
| `testtrek.c` | Rule checks, built for the host and both systems |
| `trkmsgt.c` | Checks of the message area, on the host |
| `test.sh` | Plays both builds under emu2 |

`make test` checks the message area and the rules on the host, plays a few
commands on the terminal screen of both builds under emu2, checks the option
message and runs the rule checks on both systems. `make test-games-pce` in
the repository root starts a game on the graphics screen in PCE on VGA, EGA,
CGA and Hercules adapters, and on the terminal of a monochrome adapter.
