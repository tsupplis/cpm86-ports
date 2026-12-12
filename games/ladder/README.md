# Ladder

This is the project directory for the Aztec C rewrite of Ladder for CP/M-86.
Both planned graphics modes use 640 × 200 pixels. The first playable milestone
is Easy Street, using 8 × 8 tiles on the original 79 × 20 playfield.

| Command | Display |
| --- | --- |
| `LADDER` | EGA/VGA, 16 colors (mode 0Eh) |
| `LADDER -C` or `LADDER -c` | CGA, monochrome (mode 06h) |

Both renderers share the same playfield and movement rules. The CGA tiles
use distinct silhouettes and textures so the player, rocks, solid platforms
and crumbling platforms remain recognizable in two colors.

The [archived Turbo Pascal edition](../ladder.archived/README.md) contains the
seven original maps, movement rules and high-score file layout. It supplies
the playable `LADDER.CMD` and `LADDER.DAT` on Games disk 1 while the C edition
is in development.
