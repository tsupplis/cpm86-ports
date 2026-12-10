# Sheet for CP/M-86

Run `SHEET` to start with an empty worksheet or `SHEET BUDGET.SLK` to open a saved file. The default 80×24 view shows six columns and twenty worksheet rows, including at Z255. Row and column headings are black on green. The white highlight shows the selected cell. Its address and full entry appear on line 22. Lines 23 and 24 stay in place as you work.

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

The menu provides **Go to**, **Save**, **Load**, **Clear**, **Quit**, **Row+**, **Col+**, **Range**, and **View**. Save offers the current filename. Quit asks before discarding unsaved edits. You can also type a command such as `/goto Z255`, `/save BUDGET.SLK`, or `/quit` and press Enter.

A leading equals sign introduces a formula. Use an apostrophe to force a label, such as `'0012` or `'/fees`. When editing a label, Sheet supplies the apostrophe so a numeric-looking label keeps its type. Use Clear to erase a cell.

Copied formulas translate their A1 references by the paste offset. Cut preserves the formula text. Other cells that refer to the cut source keep their original addresses. A copy stays available for repeated pastes. The clipboard uses available program memory. An oversized selection leaves the previous clipboard and the sheet intact.

Use `/insrow` or `/inscol` to insert a blank row above or a column to the left. References throughout the worksheet follow the displaced cells. An insertion that would lose a cell at the far edge or overflow a formula is rejected.

## Included examples

- `SHEET BUDGET.SLK` opens the example budget with three expenses and a total of 80. Change Food from 45 to 40 to see the total fall to 75.
- `SHEET WEEKLY.SLK` opens three weeks of unit sales. The summary starts at a mean of 12, a peak of 16 and a count of 3.

## Formulas and files

Use A1 addresses, parentheses, and the operators `+ - * / ^`. For a rectangular sum, enter `=SUM(A1:B3)`. Arithmetic binds before comparisons (`<`, `<=`, `=`, `<>`, `>=`, `>`). Functions include `ABS`, `SQRT`, `SQR`, `SIN`, `COS`, `ATAN`, `EXP`, `LN`, `LOG` (base 10), and `FACT`.

Range functions include `SUM`, `AVG` (or `AVERAGE`), `MIN`, `MAX` and `COUNT`. They accept colon ranges and comma-separated arguments, for example `=AVERAGE(B2:B4,20)`. Labels and blanks in a range are skipped.

Use comparisons in conditions, for example `=IF(B2>40,1,0)`. For sorted lookup keys, `LOOKUP(2,A2:A4)` returns the adjacent value from column B for the last key at or below 2. `NPV(0.1,B2:B4)` discounts three end-of-period cash flows at 10% per period. Other functions include `AND`, `OR`, `NOT`, `INT`, `MOD`, `ROUND`, `TAN`, `ASIN` and `ACOS`. A function may use the VisiCalc-style `@` prefix after the equals sign. Edits trigger recalculation. A circular dependency displays `#CYCLE`. Invalid expressions display `#ERROR`.

Sheet reads and writes a single-sheet SYLK subset with numeric values, labels and arithmetic formulas. It translates cell references between A1 and SYLK R1C1 notation. Column widths use SYLK width records. Sheet stores frozen title counts in its own optional file-header field. Use CP/M 8.3 filenames. Cells span A1 through Z255 and accept up to 70 characters each. Only occupied cells consume worksheet space.

## Advanced VisiCalc compatibility

The IBM Advanced Version help file (`VAV.HLP`, version `108E/VC2/IBM`) lists
52 distinct function names. Sheet implements 50, including the `LOG10` alias.
The remaining two are `LABEL` and `LCHOOSE`, which can return text from a
formula. The comparison uses the [original IBM reference disk](https://winworldpc.com/product/visicalc/advanced-ibm).
Sheet also provides `FACT`, `SQR`, `EQ`, `LT` and `GT`, and the spellings
`LOG`, `AVG` and `ARCTAN`.

- **Comparisons and sums.** Enter `=A1>B1` for a numeric comparison returning
  1 or 0. Sums saved by older Sheet releases open as sums. Both `A1:B5`
  and `A1...B5` work as ranges. Inside a list, an imported nested sum may
  display as `A1~B5`. It counts as one argument and fits the original
  70-character formula limit.
- **Lists and lookup.** `ROUND(x)` rounds to the nearest integer.
  `AND` and `OR` accept lists. `CHOOSE(2,7,9)` returns 9.
  `DOTPROD(A1:A5,B1:B5)` multiplies corresponding entries and adds them.
  `LOOKUP(key,A1:A5,2)` returns the matching value in column C. Omitting
  the offset selects column B. A key below the first entry returns `#N/A`.
- **Constants and errors.** Use `@PI`, `@TRUE`, `@FALSE`, `@NA` and
  `@ERROR` directly. `ISNA` and `ISERROR` test the two error values.
  `VALUE` returns the numeric value of its argument or zero for a text cell.
- **Finance.** `PV`, `FV`, `PMT`, `PERIODS`, `RATE`, `NPV` and `IRR` use
  end-of-period cash flows. Payments out are negative. For example,
  `=PMT(0,2,100,@NA)` returns −50. `IRR(initial,range)` takes the signed
  cash flow at time zero separately. The rate solver searches for a sign
  change outward from zero. Multiple-root cash flows may return one root,
  and a search without a bracket returns `#ERROR`.
- **Dates and times.** Serial day 0 is 1 January 1979. `MDY` normalizes
  overflow, while `VMDY` validates the date. `YEAR`, `MONTH` and `DAY`
  extract fields for years 1 through 9999. `HMS(11,60)` is noon (0.5).
  `HOUR`, `MINUTE` and `SECOND` read the time portion of a serial value.

## Screen controls

Open **View** in the slash menu, or type the commands below. Save the worksheet to keep column widths and frozen titles. Files without these settings open with the default widths and no frozen titles. Split panes and cursor linking apply to the running session.

| Command | Effect |
| --- | --- |
| `/width 14` or `/width all 14` | Set the current column or all columns to 4–75 characters, including the gutter. |
| `/freeze` | Keep rows above and columns left of the active cell visible. At B2 this fixes row 1 and column A. `/freeze off` releases them. |
| `/split h` or `/split v` | Show two views of the same sheet. Each remembers its cursor. `/split off` keeps the active pane. |
| `/pane` | Switch to the other pane. |
| `/sync on` or `/sync off` | Link or unlink the two cursors' movements. |

## Building and testing

Run `make` in this directory to build `sheet.cmd` for the CP/M-86 family. The Aztec C build links the repository's `util.lib` and the default math library (`-lm`). The CMD reserves 65,520 bytes of EXTRA memory for cell records. This leaves one paragraph below the 64 KiB segment limit for compatibility with the loader and group-size API.

Run `make test` to exercise the shipped CMD in a disposable emu2 drive. The distribution includes Sheet on `ports5.img`.


Sheet checks the file it opened or last saved before replacing it. If that file changed on disk, the current edits stay in memory and can be saved under another name. A formula syntax error or an unsupported file representation identifies the cell that must be corrected before saving.

From the repository root, `make test-sheet-pce` checks the keyboard and VGA display on a disposable CP/M-86 1.1 guest using the repository's boot image and ROMs.
