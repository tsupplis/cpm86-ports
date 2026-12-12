# Ladder

Climb Easy Street, dodge rolling rocks and reach the treasure before your
bonus runs out. This first playable edition includes one 79 × 20 level.
The clock starts with your first move.

| Command | Display |
| --- | --- |
| `LADDER` | 640 × 200 EGA/VGA, 16 colors |
| `LADDER -C` or `LADDER -c` | 640 × 200 CGA, monochrome |

Use **Left/Right** to run and **Up/Down** to climb a ladder.
**K/L** and **A/S** do the same. Running stops automatically when you reach a ladder.
Press Left or Right again to run past it, or **X** to stop anywhere. Press **Space** to
jump in place or in the direction you are running. **P** pauses or
resumes and **Q** quits. After losing a life, press **R** to retry.

Build with `make` in this directory using Aztec C 4.3. The level and
tile artwork are built into `LADDER.CMD`. The simulation in `game.c`
reads the map in `level.c` and advances one tick per call. The display
in `video.c` draws the board once and repaints individual actor cells.
`main.c` handles keyboard input, game timing and the three-life session.
