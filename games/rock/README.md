# Rock

A cave-digging game for CP/M-86. Dig through the dirt, collect the gems
the cave asks for and reach the exit before the time runs out. Rocks and
gems fall when nothing holds them. Fifteen caves are included.

![Rock on VGA, cave 1](../../images/rock.png)

| Command | Display |
| --- | --- |
| `ROCK` | 320 × 200 in 16 colors on VGA or EGA |
| `ROCK -C` | 320 × 200 in the four colors of CGA |
| `ROCK -T` | 80 × 24 color text |
| `ROCK -M` | 80 × 24 monochrome text |

Without an option the game uses VGA, then EGA, then CGA, then text,
whichever the machine has first. Options may be in lower case.
`ROCK 7` starts at cave 7. `ROCK -F MINE.CAV` plays the caves in that file
instead of the built-in ones. `ROCK -S` takes one key per step from standard
input, for scripted tests.

| Key | Action |
| --- | --- |
| Cursor keys or W A S D | Move, dig, collect, push a rock sideways |
| Shift with W A S D | Keep going that way until the next key |
| P | Pause |
| R | Give up this try and lose a life |
| Q | Quit |

## Rules

The game runs at 6 steps a second. The miner has three lives.

- A rock or a gem falls into the space below it. On top of a rock, a gem
  or a brick wall it rolls off, to the left first, if the cells beside
  and below that side are empty.
- A falling rock or gem kills what it lands on. A resting one is harmless.
- The miner can push one rock left or right into an empty cell.
- Beetles keep a wall on their left, moths on their right. Both kill by
  touch. Killing one clears the 3 × 3 cells around it, and a moth leaves
  nine gems. Steel and the exit survive every explosion.
- Slime spreads slowly into dirt and empty cells and kills beetles and
  moths that touch it. Slime that cannot spread turns into gems. Slime
  that reaches 150 cells turns into rocks.
- The exit opens when the required gems are collected. A gem is worth
  10 points, or 15 once the exit is open. Each second left at the exit
  is worth 1 point. Points stay when the miner dies. Losing the last
  life resets the score and the lives, and the cave starts again.

## Cave files

A cave file is plain text and holds any number of caves. Each cave is a
header line followed by 20 rows of up to 38 cells. Short rows end in empty
cells, and rows missing at the end of the file are empty. The steel border is added by the game. Lines that begin with `;`
and empty lines are allowed between caves.

```
cave <gems 1-99> <seconds 1-999> <name, 15 characters shown>
```

| Symbol | Cell | Symbol | Cell |
| --- | --- | --- | --- |
| space | Empty | `*` | Gem |
| `.` | Dirt | `@` | Miner, exactly one |
| `#` | Brick wall | `X` | Exit, exactly one |
| `%` | Steel | `b` | Beetle |
| `O` | Rock | `m` | Moth |
| `~` | Slime | | |

`rock.cav` holds the built-in caves and serves as an example.

## Building

Build with `make` using Aztec C 4.3. The build stores `rock.cav` in the
EXTRA group of `ROCK.CMD`, so the program needs no other file.

| File | Responsibility |
| --- | --- |
| `rock.c` | The rules of one cave. Reports the cells each step changed |
| `rkcaves.c` | Reads caves from text |
| `rkdisp.h` | What the game needs from a display |
| `rkgfx.c`, `rkart.c` | The graphics display and its pictures |
| `rktext.c` | The text display |
| `rkpanel.c` | Status and message lines |
| `rkclock.c` | Pace of the steps |
| `group.c`, `file.c` | The two sources of that text, shared from `../common` |
| `keys.c`, `pace.c`, `host.c`, `option.c` | Keys, frames, facts about the machine and options, shared from `../common` |
| `rkplay.c` | The session: the order of the caves, lives and score |
| `rkmain.c` | Options, and the choice of caves, display and key source |
| `rksolve.c` | Host tool that finds a way through each cave |

`make test` checks the rules, the cave reader and the key decoder on the host, and plays
the way through each of the fifteen caves recorded in `rock.sol`. It
then runs the native CMD under three emu2 CP/M profiles. After a change
to `rock.cav`, `make test` first finds the ways again with `rksolve.c`,
which takes about 12 seconds. A change to the rules keeps the recorded
ways, so a cave that no longer opens fails the test; `make -B rock.sol`
finds new ways when the change is intended. The ways use one fixed growth
of the slime.
`make test-games-pce` in the repository root starts the game in PCE on
VGA, EGA, CGA and monochrome adapters.
