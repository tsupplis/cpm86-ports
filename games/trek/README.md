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

The game and its commands are the same on both. On the graphics screen:

- The galaxy map shows each known quadrant with a pip for each Klingon, up
  to four, and a block for a starbase. The current quadrant is outlined.
  The long range scan adds to it, so commands 3 and 6 print no table.
- A torpedo leaves a track of dots across the sector.
- The gauges stay when the short range sensors are out; the sector goes blank.
- The messages fill five lines and then start again at the top. If some
  are still unread, `-- more --` waits for a key first. Esc at a prompt
  leaves it; at the command prompt it ends the game.

## Goal

Destroy all Klingon battle cruisers before the stardate deadline runs out.

## Setup

Enter any character as a random seed when prompted. The galaxy is an 8×8 grid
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

Energy cost = `warp × 8 × 2` units per move.

## Sector map

```
.  empty space
E  Enterprise (you)
K  Klingon
B  Starbase
*  Star
```

The sector map and the status display below are those of the terminal.

## Status display (right of sector map)

| Field              | Meaning                          |
|--------------------|----------------------------------|
| Years              | Time remaining                   |
| Stardate           | Current stardate                  |
| Condition          | GREEN / YELLOW / RED / DOCKED    |
| Quadrant           | Current quadrant (col-row, 1-8)  |
| Sector             | Position within quadrant         |
| Energy             | Available energy units           |
| Photon torpedoes   | Remaining torpedo count          |
| Klingons left      | Galaxy-wide total                |

**Condition** RED = Klingons present · YELLOW = energy < 10% · DOCKED = adjacent to starbase (repairs and resupply).

## Tips

- Dock at a starbase (move adjacent) to restore energy, torpedoes, and repair all damage.
- Phasers divide energy equally across all Klingons in the quadrant; hit strength falls off with distance.
- Torpedoes travel in a straight line and can destroy stars and starbases — be careful.
- Space storms occur randomly during warp and may damage or repair a subsystem.
- Damaged warp engines cap speed at 0.2; other damaged systems disable their command.

## Files

| File | Purpose |
| --- | --- |
| `trek.c` | The game: rules, commands and the terminal screen |
| `trek.h` | The sector map shared by the game and the graphics screen |
| `trkview.c` | The graphics screen of the CP/M-86 build |
| `board.c`, `tube.c`, `pace.c`, `host.c` | Shared from `../common`: the 320 × 200 layout on every display, the graphics mode, the pace and facts about the machine |

`make test` plays a few commands on the terminal screen of both builds under
emu2, checks the option message and runs the mission checks. The graphics
screen has no automated test.
