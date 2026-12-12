# Sheet for CP/M-86

Run `SHEET` to start with an empty worksheet or `SHEET BUDGET.SLK` to open a saved file. The default 80×24 view shows six columns and twenty worksheet rows, including at Z255. Row and column headings are black on green. The white highlight shows the selected cell. Its address and full entry appear on line 22. Lines 23 and 24 stay in place as you work.

## Using the worksheet

| Key | Action |
| --- | --- |
| Arrow keys | Move one cell. Crossing a visible edge scrolls the grid by one row or column. |
| Home / End | Select the leftmost / rightmost visible cell on this row. |
| PgUp / PgDn | Move one scrolling page in the active pane, keeping the column. The default is 20 rows, or 19 with row 1 frozen. A horizontal split also reduces the page size. |
| Ctrl-B or / → Range | Anchor a rectangle. Use the arrows or `/goto` to reach its opposite corner. Esc cancels the selection. |
| Ctrl-C / Ctrl-X | Copy / cut the rectangle, or just the current cell. |
| Ctrl-V | Paste with the current cell as the top left. Blank source cells clear the corresponding destinations. |
| Del / Ctrl-H in Ready mode | Clear the current cell and recalculate. |
| Enter | Edit the selected cell, starting with its existing entry. |
| Printable text | Start a replacement entry. |
| Left / Right while editing | Move the insertion point. Backspace removes the preceding character. |
| Enter / Esc while editing | Accept the edit / discard it and return to the grid. |
| `/` | Open the horizontal command menu. Left and Right highlight a command and show its description. Enter selects it. Esc returns to the grid. |

The row numbers use four screen positions, leaving 76 for columns. Dots at the right of the header indicate more columns when there is spare space. When a wide column scrolls in from the right, Sheet fits it into the space just freed. Its saved width stays the same.

For a quick example, type `10` in A1 and press Enter. Press Down, type `15`, and press Enter. Press Right, then Up to select B1. Enter `=A1+A2` to see 25. Return to A1 and press Enter to edit the original 10.

The menu provides **Go to**, **Save**, **Load**, **Clear**, **Quit**, **Row+**, **Col+**, **Range**, **View**, **FillDn**, **FillRt**, **Format**, and **Print**. You can select an item or type a command such as `/goto Z255` and press Enter.

**Saving and loading.** Save offers the current filename. Use `/save MYCOPY.SLK` to save under a different name. Use an 8.3 name without wildcards. Sheet rejects longer names before CP/M can truncate them. Sheet checks the file it opened or last saved before replacing it. If that file changed on disk, your edits stay in memory and you can save them under another name. If a formula or cell cannot be written to SYLK, Sheet identifies the cell to correct.

`/load FILE.SLK` requires a worksheet with no unsaved changes. Save first to keep your work. To discard edits, choose **Quit** and confirm, or type `/quit!`.

A leading equals sign introduces a formula. Use an apostrophe to force a label, such as `'0012` or `'/fees`. When editing a label, Sheet supplies the apostrophe so a numeric-looking label keeps its type. Use Clear to erase a cell.

In a copied formula, `B1` moves by the paste offset, `$B1` keeps column B,
`B$1` keeps row 1, and `$B$1` keeps both. The same rules apply to each
endpoint of a range. If a translation would put the end before the start, Sheet leaves the whole paste or fill unapplied. For example, copy `=B3*$B$1` one column right to
get `=C3*$B$1`. Cut preserves the formula text. Other cells that refer to the cut source keep their original addresses. A copy stays available for repeated pastes. The clipboard uses available program memory. An oversized selection leaves the previous clipboard and the sheet intact.

Mark a rectangle with Ctrl-B and choose **FillDn** (`/filldown`) to repeat
its top row, or **FillRt** (`/fillright`) to repeat its left column. Labels
and numbers copy as entered. A blank clears its destinations. Each formula
moves relative to its source, using the same `$` rules as copy. If any copy
exceeds the worksheet or formula limits, the selection and its contents stay
intact. Fill leaves the clipboard available for paste.

Use `/insrow` or `/inscol` to insert a blank row above or a column to the left. References throughout the worksheet follow the displaced cells, including references marked with `$`. An insertion that would lose a cell at the far edge or overflow a formula is rejected.

### Deleting and moving cells

Type `/delrow` or `/delcol` to remove the cursor's row or column. Surviving
cells and their numeric formats shift up or left. Formula ranges contract
around the deletion. A reference with no surviving target displays
`#REF!` and keeps that error after saving and reopening. The formula bar
shows which reference was lost. Column widths and frozen headings remain
properties of the display positions.

To move a block, mark it with Ctrl-B, move to its opposite corner, and
type `/move D5` to place its top-left cell at D5. An unmarked move takes
the current cell. Overlap is supported. Formulas throughout the worksheet
follow targets inside the source, including fixed references. References
to other locations keep their addresses. Blank cells in the block erase
their destinations. Number formats travel with the cells. The clipboard
remains available for paste.

A formula range can move as a unit or stay outside the source. If it
crosses the source boundary, Sheet rejects the move before changing cells.
The same applies when the destination or a rewritten formula exceeds a
worksheet limit.

### Number formats

Use `/format fixed 2` for amounts, `/format percent 1` for rates,
`/format date` for a date, or `/format general` to restore the usual
display. Fixed and percent accept 0 through 6 decimal places. Formats apply
to the current cell or the Ctrl-B selection, including blank cells. Prefix
the format with `col` to set the default for the selected columns and clear
their individual overrides. For example, `/format col fixed 2` also applies
to future entries in that column.

A stored rate of 0.075 displays as 7.50% with `percent 2`. Formulas still
use 0.075. Dates display as YYYY-MM-DD using Sheet's calendar, where zero is
1979-01-01. Hash marks fill a field when the formatted value is too wide
or the date falls outside years 1–9999. Widening the column restores the
full display. Paste and fill retain the destination's format.

Sheet writes fixed and percentage formats as SYLK cell or column format
records. It preserves its 1979 date epoch with the optional `ZDATE1979`
field. A reader that ignores this field sees the numeric serial.

### Printing a report

Mark the rectangle with Ctrl-B and select **Print**, or type
`/print BUDGET.PRN`. With no mark, Sheet prints the current cell.
Use an 8.3 filename ending in `.PRN`, optionally with a drive prefix.
The report includes unsaved edits. Export keeps the selection active.

Pages hold up to 80 columns of text and 60 worksheet rows. Sheet prints
whole worksheet columns at their saved widths, working across each band
of rows before continuing down. Frozen rows and columns inside the
selection repeat as headings. For example, freeze at B2 and select A1:M20
to repeat row 1 and column A. If the headings leave too little room for a
data column, narrow a column or reduce the frozen area and print again.

Labels, amounts, dates and formula errors use the grid's display format.
The file uses CRLF line endings and a form feed between pages.

## Included examples

- `SHEET BUDGET.SLK` opens the example budget with three expenses and a total of 80. Change Food from 45 to 40 to see the total fall to 75.
- `SHEET WEEKLY.SLK` opens three weeks of unit sales. The summary starts at a mean of 12, a peak of 16 and a count of 3.

## Formulas and files

Use A1 addresses, parentheses, and the operators `+ - * / ^`. For a rectangular sum, enter `=SUM(A1:B3)`. Arithmetic binds before comparisons (`<`, `<=`, `=`, `<>`, `>=`, `>`). A function may use the VisiCalc-style `@` prefix after the equals sign. Edits trigger recalculation. A circular dependency displays `#CYCLE`. Invalid expressions display `#ERROR`.

### Formula reference

Brackets below mark optional arguments. A list can mix individual values and ranges. In `WEEKLY.SLK`, B2:B4 contains 8, 12 and 16.

| Use | Functions and arguments | Example |
| --- | --- | --- |
| Summaries | `SUM(list)`, `AVERAGE(list)` or `AVG(list)`, `MIN(list)`, `MAX(list)`, `COUNT(list)`. These skip labels and blanks in ranges. | `=AVERAGE(B2:B4,20)` gives 14 in WEEKLY. |
| Arithmetic | `ABS(x)`, `INT(x)`, `SQR(x)`, `SQRT(x)`, `FACT(x)`, `EXP(x)`, `LN(x)`, `LOG(x)` or `LOG10(x)`, `MOD(x,y)`, `ROUND(x[,digits])` | `=ROUND(123,-1)` gives 120. Omit digits to round to a whole number. |
| Trigonometry | `SIN(x)`, `COS(x)`, `TAN(x)`, `ASIN(x)`, `ACOS(x)`, `ATAN(x)` or `ARCTAN(x)`. Angles are in radians. | `=SIN(@PI/2)` gives 1. |
| Logic | `IF(test,yes,no)`, `AND(list)`, `OR(list)`, `NOT(x)`, `EQ(x,y)`, `LT(x,y)`, `GT(x,y)`, `@TRUE`, `@FALSE` | `=IF(0,1/0,8)` gives 8. Only the selected branch contributes to the result. |
| Lookup and selection | `LOOKUP(key,sorted_range[,offset])`, `CHOOSE(index,list)`, `DOTPROD(range1,range2)` | `=LOOKUP(2,A2:A4)` gives 12 in WEEKLY. Keys run down a column or across a row. The default offset of 1 reads the adjacent column or row. |
| Errors and values | `@NA`, `@ERROR`, `ISNA(x)`, `ISERROR(x)`, `VALUE(x)` | `=ISNA(@NA)` gives 1. |
| Annuities | `PV(rate,periods,payment[,future])`, `FV(rate,periods,payment[,present])`, `PMT(rate,periods,present[,future])` | `=PMT(0,2,100)` gives −50 per period. |
| Term and rate | `PERIODS(rate,payment,present[,future])`, `RATE(periods,payment,present[,future])` | `=RATE(2,0,-100,121)` gives 0.1, or 10% per period. |
| Cash-flow series | `NPV(rate,range)`, `IRR(initial,range)`. Supply successive periods in one row or column. | With 110 in A1, `=NPV(0.1,A1:A1)` gives 100. |
| Calendar | `MDY(month,day,year)`, `VMDY(month,day,year)`, `YEAR(serial)`, `MONTH(serial)`, `DAY(serial)` | `=MDY(1,1,1979)` gives 0, the first day of the Sheet epoch. |
| Time | `HMS(hour,minute[,second])`, `HOUR(serial)`, `MINUTE(serial)`, `SECOND(serial)` | `=HMS(12,0)` gives 0.5, or noon. |

### Worksheet files

Sheet reads and writes a single-sheet SYLK subset with numeric values, labels and arithmetic formulas. It translates cell references between A1 and SYLK R1C1 notation. New saves use the producer ID `PSHEET2` and preserve fixed and relative coordinates. Files from the original `PSHEET` writer retain their original relative-copy behavior. Column widths use SYLK width records. Sheet stores frozen title counts in its own optional file-header field. Use CP/M 8.3 filenames. Cells span A1 through Z255 and accept up to 70 characters each. Only occupied cells consume worksheet space.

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
| `/width 14` or `/width all 14` | Set the current column or all columns to 4–76 characters, including the gutter. |
| `/freeze` | Keep rows above and columns left of the active cell visible. At B2 this fixes row 1 and column A. `/freeze off` releases them. |
| `/split h` or `/split v` | Show two views of the same sheet. Each remembers its cursor. `/split off` keeps the active pane. |
| `/pane` | Switch to the other pane. |
| `/sync on` or `/sync off` | Link or unlink the two cursors' movements. When linked, PgUp and PgDn scroll both panes by one active-pane page, preserving their offset until a sheet edge is reached. |

## Building and testing

Run `make` in this directory to build `sheet.cmd` for the CP/M-86 family. The Aztec C build links the repository's `util.lib` and the optional-8087 math library (`-mfloat=auto -lm`), which uses software floating point when the coprocessor is absent. The CMD reserves 65,520 bytes of EXTRA memory for cell records. This leaves one paragraph below the 64 KiB segment limit for compatibility with the loader and group-size API.

Run `make test` to exercise the shipped CMD in a disposable emu2 drive. The distribution includes Sheet on `ports5.img`.

From the repository root, `make test-sheet-pce` checks the keyboard and VGA display on a disposable CP/M-86 1.1 guest using the repository's boot image and ROMs.
