# Sheet for CP/M-86

Run `SHEET` to start with an empty worksheet or `SHEET BUDGET.SLK` to open a saved file. The grid shows six columns and twelve rows at a time. An asterisk marks the active cell. Its address and full entry appear below the grid.

## Entering a worksheet

Type each line below and press Enter. This example calculates a total of 25 in B1 and saves the worksheet.

```text
10
/down
15
/goto B1
=A1+A2
/save BUDGET.SLK
/quit
```

Typing a value replaces the active cell. A leading equals sign introduces a formula. Other entries are numbers or labels. Use an apostrophe to force a label, such as `'0012` or `'/fees`. A blank input line moves down. Use `/clear` to erase the active cell.

| Command | Action |
| --- | --- |
| `/goto Z255` | Select a cell by address. |
| `/left`, `/right`, `/up`, `/down` | Move one cell. |
| `/save [FILE.SLK]` or `/s` | Save to the named file, or reuse the current filename. |
| `/load FILE.SLK` or `/l FILE.SLK` | Open another file after saving edits. |
| `/quit` | Exit a saved worksheet. |
| `/quit!` | Discard unsaved edits and exit. |

## Formulas and files

Use A1 addresses, parentheses, and the operators `+ - * / ^`. For a rectangular sum, enter `=A1>B3`. Functions include `ABS`, `SQRT`, `SQR`, `SIN`, `COS`, `ATAN`, `EXP`, `LN`, `LOG` (base 10), and `FACT`. Edits trigger recalculation. A circular dependency displays `#CYCLE`. Invalid expressions display `#ERROR`.

Sheet reads and writes a single-sheet SYLK subset with numeric values, labels and arithmetic formulas. It translates cell references between A1 and SYLK R1C1 notation. Formatting is omitted. Use CP/M 8.3 filenames. Cells span A1 through Z255 and accept up to 70 characters each. Only occupied cells consume worksheet space.

## Building and testing

Run `make` in this directory to build `sheet.cmd` for the CP/M-86 family. The Aztec C build links the repository's `util.lib` and `-lm87s` for optional 8087 support. The CMD reserves 65,520 bytes of EXTRA memory for cell records. This leaves one paragraph below the 64 KiB segment limit for compatibility with the loader and group-size API.

Run `make test` to exercise the shipped CMD in a disposable emu2 drive. The distribution includes Sheet on `ports5.img`.
