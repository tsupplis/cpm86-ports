# Sheet for CP/M-86

Run `SHEET` to start with an empty worksheet or `SHEET BUDGET.SLK` to open a saved file. The 80×24 display keeps six columns and twenty worksheet rows visible, including at Z255. Row and column headings are black on green. The white highlight shows the selected cell. Its address and full entry appear on line 22. Lines 23 and 24 stay in place as you work.

## Using the worksheet

| Key | Action |
| --- | --- |
| Arrow keys | Move the highlight one cell. |
| Home / End | Select the leftmost / rightmost visible cell on this row. |
| PgUp / PgDn | Move twenty rows and keep the column, stopping at row 1 or 255. |
| Ctrl-B or / → Range | Anchor a rectangle. Move to its opposite corner. Esc cancels the selection. |
| Ctrl-C / Ctrl-X | Copy / cut the rectangle, or just the current cell. |
| Ctrl-V | Paste with the current cell as the top left. Blank source cells clear the corresponding destinations. |
| Del / Ctrl-H in Ready mode | Clear the current cell and recalculate. |
| Enter | Edit the selected cell, starting with its existing entry. |
| Printable text | Start a replacement entry. |
| Left / Right while editing | Move the insertion point. Backspace removes the preceding character. |
| Enter / Esc while editing | Accept the edit / discard it and return to the grid. |
| `/` | Open the horizontal command menu. Left and Right highlight a command and show its description. Enter selects it. Esc returns to the grid. |

For a quick example, type `10` in A1 and press Enter. Press Down, type `15`, and press Enter. Press Right, then Up to select B1. Enter `=A1+A2` to see 25. Return to A1 and press Enter to edit the original 10.

The menu provides **Go to**, **Save**, **Load**, **Clear**, **Quit**, **Row+**, **Col+**, and **Range**. Save offers the current filename. Quit asks before discarding unsaved edits. You can also type a command such as `/goto Z255`, `/save BUDGET.SLK`, or `/quit` and press Enter.

A leading equals sign introduces a formula. Use an apostrophe to force a label, such as `'0012` or `'/fees`. When editing a label, Sheet supplies the apostrophe so a numeric-looking label keeps its type. Use Clear to erase a cell.

Copied formulas translate their A1 references by the paste offset. Cut preserves the formula text. Other cells that refer to the cut source keep their original addresses. A copy stays available for repeated pastes. The clipboard uses available program memory. An oversized selection leaves the previous clipboard and the sheet intact.

Use `/insrow` or `/inscol` to insert a blank row above or a column to the left. References throughout the worksheet follow the displaced cells. An insertion that would lose a cell at the far edge or overflow a formula is rejected.

## Included examples

- `SHEET BUDGET.SLK` opens the example budget with three expenses and a total of 80. Change Food from 45 to 40 to see the total fall to 75.
- `SHEET WEEKLY.SLK` opens three weeks of unit sales. The summary starts at a mean of 12, a peak of 16 and a count of 3.

## Formulas and files

Use A1 addresses, parentheses, and the operators `+ - * / ^`. For a rectangular sum, enter `=A1>B3`. Functions include `ABS`, `SQRT`, `SQR`, `SIN`, `COS`, `ATAN`, `EXP`, `LN`, `LOG` (base 10), and `FACT`.

Range functions include `SUM`, `AVG` (or `AVERAGE`), `MIN`, `MAX` and `COUNT`. They accept colon ranges and comma-separated arguments, for example `=AVERAGE(B2:B4,20)`. Labels and blanks in a range are skipped.

Use `IF` with `GT`, `LT` or `EQ` for comparisons, for example `=IF(GT(B2,40),1,0)`. For sorted lookup keys, `LOOKUP(2,A2:A4)` returns the adjacent value from column B for the last key at or below 2. `NPV(0.1,B2:B4)` discounts three end-of-period cash flows at 10% per period. Other functions include `AND`, `OR`, `NOT`, `INT`, `MOD`, `ROUND`, `TAN`, `ASIN` and `ACOS`. A function may use the VisiCalc-style `@` prefix after the equals sign. Edits trigger recalculation. A circular dependency displays `#CYCLE`. Invalid expressions display `#ERROR`.

Sheet reads and writes a single-sheet SYLK subset with numeric values, labels and arithmetic formulas. It translates cell references between A1 and SYLK R1C1 notation. Formatting is omitted. Use CP/M 8.3 filenames. Cells span A1 through Z255 and accept up to 70 characters each. Only occupied cells consume worksheet space.

## Building and testing

Run `make` in this directory to build `sheet.cmd` for the CP/M-86 family. The Aztec C build links the repository's `util.lib` and the default math library (`-lm`). The CMD reserves 65,520 bytes of EXTRA memory for cell records. This leaves one paragraph below the 64 KiB segment limit for compatibility with the loader and group-size API.

Run `make test` to exercise the shipped CMD in a disposable emu2 drive. The distribution includes Sheet on `ports5.img`.
