# Sheet for CP/M-86

Sheet is a keyboard-driven spreadsheet with 52 columns (A through AZ) and
255 rows. Use **SYLK** to save a working spreadsheet, **CSV or TSV** to
exchange data, and **PRN** for a paginated text report.

[First worksheet](#first-worksheet) · [Keyboard](#using-the-worksheet) ·
[Commands](#command-reference) · [Formulas](#formula-reference) ·
[CSV and TSV](#csv-and-tsv) · [Screen controls](#screen-controls) ·
[Troubleshooting](#troubleshooting) · [Build and test](#building-and-testing)

## Starting Sheet

Copy `SHEET.CMD`, `SHSYLK.OVR`, `SHEDIT.OVR` and `SHUTIL.OVR` from the same
build to one trusted program disk. The distribution includes all four on
`prod-1.img`, along with `BUDGET.SLK` and `WEEKLY.SLK`. Keep that disk
available while you work. Sheet loads the overlays as you use commands.

Select the program drive at the CP/M prompt, then enter one of these commands.

| At the CP/M prompt | What opens |
| --- | --- |
| `SHEET` | A blank worksheet at A1 |
| `SHEET BUDGET.SLK` | The supplied example with a total of 80 |
| `SHEET B:SALES.CSV` | Data from drive B, with `B:SALES.SLK` suggested for Save |

To start from A when the program and worksheet are both on B, use
`B:SHEET B:TEST.SLK`. CP/M supplies no program path. If A has neither
`SHEET.CMD` nor `SHSYLK.OVR`, Sheet checks B for `SHEET.CMD` and uses B
for overlays when it finds the program there. Opening another worksheet
later leaves the overlay drive unchanged.

## First worksheet

At the CP/M prompt, run `SHEET BUDGET.SLK`. Use a writable copy of the
example disk with room for new files. Choose unused names for the outputs.

The highlight marks the active cell. Line 22 shows its address and full
entry, including the formula behind a calculated value. Line 23 shows
messages. Line 24 shows **Ready**, the marked range or the current prompt.

At **Ready**, press Enter after each entry or command below. You can type
the entire command beginning with `/`. The menu opens on the first slash
and switches to command entry when you type the next character.

| Step | Enter in order | What to check |
| --- | --- | --- |
| 1. Change an amount | `/goto B2`, `40` | Food drops from 45 to 40. The total in B5 becomes 75. |
| 2. Add a column | `/goto C1`, `Share`, `/goto C2`, `=B2/$B$5` | C2 holds Food's share of the total. The dollar signs keep the total fixed. |
| 3. Fill the formula down | `/range`, `/goto C4`, `/filldown` | C4 now contains `=B4/$B$5`. Fill releases the mark. |
| 4. Show percentages | `/goto C2`, `/range`, `/goto C4`, `/format percent 1` | C2 through C4 show 53.3%, 26.7% and 20.0%. |
| 5. Save a working copy | `/save MYBUDGET.SLK` | **Saved** appears. The original example stays unchanged. |
| 6. Share a report | `/goto A1`, `/range`, `/goto C5`, `/export SHARES.CSV formatted`, `/print SHARES.PRN` | Both files contain the same rectangle. Export keeps it marked for Print. |
| 7. Finish | `/quit` | At the CP/M prompt, use `SHEET MYBUDGET.SLK` to resume work. |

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

The default 80×24 view shows six columns and twenty worksheet rows. The row numbers use four screen positions, leaving 76 for columns. Dots at the right of the header indicate more columns when there is spare space. When a wide column scrolls in from the right, Sheet fits it into the space just freed. Its saved width stays the same.

On a blank worksheet, type `10` in A1 and press Enter. Press Down, type `15`, and press Enter. Press Right, then Up to select B1. Enter `=A1+A2` to see 25. Return to A1 and press Enter to edit the original 10.

## Command reference

Press `/` and use Left or Right to choose a menu item. Left from **Go to**
wraps to **Export**. Press Enter to select or Esc to cancel. You can also
type any of these commands directly. Command names ignore case. Use the
lowercase option spellings shown here for formats and screen controls.

| Task | Typed commands | Menu or shortcut |
| --- | --- | --- |
| Jump or move | `/goto AZ255`, `/left`, `/right`, `/up`, `/down` | **Go to** or arrow keys |
| Mark a rectangle | `/range`, then `/goto C5` | **Range** or Ctrl-B, then arrows |
| Clear the current cell | `/clear` | **Clear** or Ctrl-H |
| Fill from the first row or column | `/filldown`, `/fillright` | **FillD**, **FillR** |
| Insert above or to the left | `/insrow`, `/inscol` | **Row+**, **Col+** |
| Delete a row or column | `/delrow`, `/delcol` | Typed commands |
| Move a block | `/move D5` | Typed command |
| Format cells | `/format fixed 2`, `/format col date` | **Fmt**, then enter only the options |
| Adjust the view | `/view` | **View**, then W width, F freeze, S split, P pane or L link |
| Open a file | `/load FILE.SLK`, `/l FILE.CSV` | **Load** |
| Save the whole worksheet | `/save`, `/s`, `/save COPY.SLK` | **Save** |
| Write delimited data | `/export OUT.CSV`, `/export OUT.TSV` | **Export** |
| Write a text report | `/print OUT.PRN` | **Print** |
| Show the short keyboard reminder | `/help` | The hint on line 23 |
| Exit | `/quit`, `/quit!` | **Quit** asks before discarding edits |

### Saving, loading and quitting

Use an 8.3 filename, optionally prefixed with a drive such as `B:`.
Use `.SLK` for a worksheet and include the extension when typing the name.
Save writes the whole sheet even when a rectangle is marked. For a new
sheet, enter a name with **Save** or type `/save PLAN.SLK`. After that,
`/save` updates the working file. In the Save prompt, backspace over the
suggested name to change it.

**Choose an unused name for a copy.** Saving under a different name can
replace an existing file without confirmation. Sheet checks the last
opened or saved worksheet for changes on disk before replacing it.
The first save after a CSV or TSV import requires a new file.
Save rejects `.CSV`, `.TSV`, `.CMD` and `.OVR` destinations.

Load replaces the current sheet. Save any edits first. While edits are
pending, typed `/quit` leaves you in Sheet. Choose **Quit** and press Y
to discard the edits, or type `/quit!` to discard them immediately.
Sheet has no undo command. Save a copy before a large move or deletion.

### Entering and copying data

A leading equals sign introduces a formula. Use an apostrophe to force a label, such as `'0012` or `'/fees`. When editing a label, Sheet supplies the apostrophe so a numeric-looking label keeps its type. Use Clear to erase a cell.

In a copied formula, `B1` moves by the paste offset, `$B1` keeps column B,
`B$1` keeps row 1, and `$B$1` keeps both. The same rules apply to each
endpoint of a range. If a translation would put the end before the start, Sheet leaves the whole paste or fill unapplied. For example, copy `=B3*$B$1` one column right to
get `=C3*$B$1`. Cut preserves the formula text. Other cells that refer to the cut source keep their original addresses. A copy stays available for repeated pastes. The clipboard uses available program memory. An oversized selection leaves the previous clipboard and the sheet intact.

Mark a rectangle with Ctrl-B and choose **FillD** (`/filldown`) to repeat
its top row, or **FillR** (`/fillright`) to repeat its left column. Labels
and numbers copy as entered. A blank clears its destinations. Each formula
moves relative to its source, using the same `$` rules as copy. If any copy
exceeds the worksheet or formula limits, the selection and its contents stay
intact. Fill leaves the clipboard available for paste.

Use `/insrow` or `/inscol` to insert a blank row above or a column to the left. References throughout the worksheet follow the displaced cells, including references marked with `$`. An insertion that would lose a cell at the far edge or overflow a formula is rejected.

### Deleting and moving cells

Type `/delrow` or `/delcol` to remove the cursor's row or column. Surviving
cells and their numeric formats shift up or left. Formula ranges contract
around the deletion. A reference with no surviving target displays
`#REF!` in the formula bar and keeps that error after saving and reopening.
Column widths and frozen headings stay at their display positions.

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
The report includes unsaved edits. Print keeps the selection active.
The command writes a file and replaces an existing report of that name.
It does not send output directly to a printer.

Pages hold up to 80 columns of text and 60 worksheet rows. Sheet prints
whole worksheet columns at their saved widths, working across each band
of rows before continuing down. Frozen rows and columns inside the
selection repeat as headings. For example, freeze at B2 and select A1:M20
to repeat row 1 and column A. If the headings leave too little room for a
data column, narrow a column or reduce the frozen area and print again.

Labels, amounts, dates and formula errors use the grid's display format.
The file uses CRLF line endings and a form feed between pages.

### Copying between worksheets

Copy the source range with Ctrl-C. Save any pending changes, then use
`/load` to open the destination. Select its top-left cell and press Ctrl-V.
The clipboard survives the load. Paste replaces the entire destination
rectangle, including blanks. Check translated references and save the
destination under a new name if you want to keep the original.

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

### CSV and TSV

Open a delimited file with `SHEET SALES.CSV`, the Load menu, or
`/load SALES.CSV`. Sheet suggests `SALES.SLK` on Save. The first save
after an import requires an unused name. If `SALES.SLK` already exists,
use a new name such as `/save APRIL.SLK`. Save always writes SYLK and
rejects CSV and TSV destinations.

| Command | Result |
| --- | --- |
| `/load SALES.CSV` | Use the first unquoted comma, semicolon or tab as the separator. |
| `/load SALES.TSV` | Use tabs, leaving commas and semicolons in the data. |
| `/load SALES.CSV semicolon` | Specify the separator explicitly. Other choices are `comma` and `tab`. |
| `/export OUT.CSV` | Write numbers and calculated values with comma separators. |
| `/export OUT.TSV formulas` | Write formulas as quoted text including the initial equals sign. |
| `/export OUT.CSV formatted semicolon` | Apply number formats and use semicolon separators. |

Export writes the Ctrl-B rectangle or, without a selection, the rectangle
from A1 through the last occupied row and column. It keeps the selection,
active worksheet name and unsaved edits. **Export replaces the named file**,
so choose a different name to keep the original. The optional mode is
`values` (default), `formulas` or `formatted`. The separator can also be
overridden on export. Use SYLK to preserve formulas, formatting and layout.
When you reopen an export, formula text stays text. Dates and percentages
in a formatted export also reopen as labels. For numeric analysis in another
sheet, choose the default values mode.

Quoted fields and identifiers such as `0012` stay text. Double a quote
inside a quoted field. An unquoted empty field is blank. Formula-like input
is always text. Sheet accepts CRLF and LF lines, a final line without a
newline, an optional UTF-8 byte order mark and CP/M Ctrl-Z. It performs no
character-set conversion. Each field must fit one 70-byte cell on one line.
Malformed records and imports exceeding the grid or available cell storage
trigger the same rollback as a failed SYLK load.

### Worksheet files

Sheet reads and writes a single-sheet SYLK subset with numeric values, labels and arithmetic formulas. It translates cell references between A1 and SYLK R1C1 notation. New saves use the producer ID `PSHEET2` and preserve fixed and relative coordinates. Files from the original `PSHEET` writer retain their original relative-copy behavior. Column widths use SYLK width records. Sheet stores frozen title counts in its own optional file-header field. Use CP/M 8.3 filenames. The worksheet has 52 columns (A through Z, then AA through AZ) and 255 rows. Each cell accepts up to 70 characters. Only occupied cells use the 65,520-byte cell store. A worksheet using columns AA through AZ requires a version of Sheet that supports 52 columns.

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

## Troubleshooting

| What you see | What to do |
| --- | --- |
| `Cannot open shutil.ovr` or another overlay | Check the program drive. Restore the missing or damaged file from the same build and retry. Keep the program disk in place during editing. |
| `Save first, or quit and discard changes` | Use `/save` or `/save COPY.SLK` before loading a different file. |
| `File changed on disk` | Save to an unused name. Another writer may have changed the worksheet, or the suggested name after CSV import may already exist. |
| `Cannot save formula in C4` | Use `/goto C4`, press Enter and correct the expression. Save again. |
| `Cannot reserve rollback file` | Loading over a populated sheet needs temporary space on the input drive. Use a writable disk with free space. |
| `Cannot create temporary file` | Check free space and write protection on the destination drive. Retry with a new file on a writable drive. |
| `Cannot reserve worksheet formats` | Copy one blank cell to replace a large clipboard, then try Load again. |
| `Worksheet full` | The packed cell store is full even if some grid positions are blank. Shorten labels, clear unneeded cells or split the data across files. |
| `Invalid CSV field` or `CSV field too long` | Check the separator, doubled quotes, embedded line breaks and 70-byte field limit. |
| `#ERROR` or `#CYCLE` | Check the expression and its inputs, or break the chain of references leading back to the same cell. |
| `#REF!` or `#N/A` | Replace a lost reference, or check whether a lookup or input value is unavailable. |
| A row of `#` signs | Widen the column with `/width 16` or check the value and date range. |

## Building and testing

Run `make` in this directory to build `sheet.cmd` for the CP/M-86 family. The Aztec C build links the repository's `util.lib` and the optional-8087 math library (`-mfloat=auto -lm`), which uses software floating point when the coprocessor is absent. The CMD reserves 65,520 bytes of EXTRA memory for cell records. This leaves one paragraph below the 64 KiB segment limit for compatibility with the loader and group-size API.

Aztec links three overlays against the same resident program. They use
one slot of 5,632 code bytes and 512 data bytes. Each call returns before
another overlay can load. Static variables in an overlay need an initializer;
`make test` checks this. The resident program owns the clipboard, layout,
formats, calculation engine, file version checks and load rollback.

| Overlay | Operations |
| --- | --- |
| `SHSYLK.OVR` | Read and write SYLK, including expression translation |
| `SHEDIT.OVR` | Paste, fill, move, insert, delete and rewrite references |
| `SHUTIL.OVR` | CSV and TSV import/export, number format commands and printing |

Single-pane scrolling uses an optional 1,680-byte heap cache for up to
120 formatted cells. Sheet releases it before clipboard operations, edits
and file commands. If memory is tight, scrolling continues with the regular
formatter, which also handles split panes and fields wider than 11 characters.
The worksheet retains its full 65,520 bytes of EXTRA storage.

The 52-column format table takes 13 KiB in DATA. Loading temporarily needs
another 13 KiB to preserve the current formats if the load fails. Sheet
reserves 8 KiB for the stack. If a large clipboard prevents a load, copy
a single blank cell to release the previous selection and try again.

Run `make test` to exercise the shipped CMD in a disposable emu2 drive. The distribution includes Sheet on `prod-1.img`.

From the repository root, `make test-sheet-pce` checks the keyboard and VGA display on a disposable CP/M-86 1.1 guest using the repository's boot image and ROMs.
