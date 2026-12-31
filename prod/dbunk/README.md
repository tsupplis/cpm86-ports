# DBUNK for CP/M-86

DBUNK lets you create, browse and edit one dBASE III table at a time.
Each row is a **record**. Each column is a **field**. The `.DBF` file holds
the records. An optional `.NDX` file lets you find a value quickly or view
the records in a different order.

[First session](#first-session) · [Keyboard](#keyboard-reference) ·
[Commands](#command-reference) · [Search and indexes](#search-and-indexes) ·
[Recovery](#data-safety-and-recovery) · [Build and tests](#build-and-tests)

## Installation and compatibility

Copy `DBUNK.CMD` from `prod.zip` or the `prod-1.img` floppy in `disks.zip`.
It runs as a single executable. The screenshots below show the production
program in PCE on CP/M-86 1.1. The keyboard and file tests also run on
Concurrent CP/M-86 3.1.

**Can I run a dBASE .PRG file?** No. DBUNK accepts interactive commands
at the dot prompt. It has no `DO` command, program interpreter, variables,
loops or conditional execution. Enter examples one command at a time.
The test-only script driver is not part of the release.

DBUNK supports character, numeric, date and logical fields. It does not
support memo files, joins or simultaneous work areas. Use exclusive access
to the table and index, including on multiuser systems.

## Try the demo

Copy `DEMO.DBF` and `DEMO.NDX` from `prod.zip` or `prod-1.img` to a
writable drive. Run `DBUNK` there and enter these commands at the dot prompt.

```text
USE DEMO
SET INDEX TO DEMO
SEEK "IBM PC 5150"
SET ORDER TO INDEX
GO TOP
BROWSE
```

`SEEK` finds record 8 in Gallery B. `BROWSE` shows all 16 computers
in model order. Press **Esc** and type `QUIT` to exit.

## First session

Start on a writable drive with room for two new files, `LEDGER.DBF` and
`BYNAME.NDX`. Choose unused names so you do not rebuild an existing index.
At the CP/M prompt, type `DBUNK` and press Enter. At the `.` prompt, type
only the command. DBUNK supplies the dot. Commands and field names ignore
case. **Character data is case-sensitive**, so use lowercase `ben` and `ada`
in this example.

### 1. Define the ledger

Type `CREATE LEDGER`. At `Field>` enter each of the following declarations,
pressing Enter once after each line.

```text
NAME C 16
FEE N 8 2
DUE D
```

![CREATE showing NAME, FEE and DUE with a record size of 33 bytes](images/create.png)

`NAME` holds 16 characters, `FEE` takes eight positions including the decimal
point and two fractional digits, and `DUE` stores an eight-digit date. The
33rd byte marks whether the record is deleted. Check the three rows, then
press **Ctrl-W** to create and open the empty table.

### 2. Enter two records

Type `APPEND`. Enter the values below without quotation marks. Press **Down**
after the name and fee. Press **Ctrl-W** after each date.

| Record | NAME | FEE | DUE |
| --- | --- | --- | --- |
| 1 | ben | 20 | 20270215 |
| 2 | ada | 12 | 20270131 |

![APPEND showing the second record with three unsaved fields](images/append.png)

A star beside a field means you changed it. The screenshot shows the second
record just before saving. When **New record 3** appears, press **Esc**.
Your two saved records remain. Ctrl-W on an empty form would save a blank row.

### 3. Browse by name

At the dot prompt, enter these commands in order.

```text
INDEX ON NAME TO BYNAME
SET ORDER TO INDEX
GO TOP
BROWSE
```

Press **Right** once to select `FEE`. The highlighted row is `ada`. The
status line says **Record 2 of 2** because Ada was entered second. Sorting
the view leaves the physical record numbers unchanged.

![BROWSE in NAME order with record 2 first and the FEE column selected](images/browse.png)

### 4. Correct a fee

Press **Enter** to edit the selected record at `FEE`. Press **Ctrl-U** to
clear `12.00`, then type `15`.

![EDIT with a pending change to the fee on record 2](images/edit.png)

Press **Ctrl-W** to save. The browser now shows `15.00`. Press **Esc** to
return to the dot prompt. To edit the current record directly from the
prompt, use `EDIT`. It starts at the first field.

### 5. Reopen and check the result

```text
CLOSE
USE LEDGER
SET INDEX TO BYNAME
SEEK ada
LIST
```

![Dot prompt showing SEEK finding record 2 with fee 15.00 and LIST showing both records](images/prompt.png)

`SEEK` finds Ada through the attached index. `LIST` shows Ben first because
attaching an index starts in physical order. Use `SET ORDER TO INDEX` and
`GO TOP` again when you want to browse alphabetically.

### 6. Get help and quit

Type `HELP` to open the command reference, or `HELP APPEND` to jump to
a topic. Use the first command word, for example `HELP SET`.

![HELP showing the first page of commands and navigation keys](images/help.png)

Press **Esc** to return to the prompt. Type `CLOSE` to close the table and
`QUIT` to return to CP/M. `QUIT` also closes an open table.

## Keyboard reference

Hold Ctrl while pressing the named letter. **Esc** acts on the current
screen. In an editor it cancels the draft. In the browser it returns to
the prompt.

| Screen | Keys | Action |
| --- | --- | --- |
| Dot prompt | Enter | Execute the command |
| Dot prompt | Esc or Ctrl-U | Clear the line |
| Dot prompt | Ctrl-Z on an empty line | Exit DBUNK |
| Prompt, CREATE, EDIT, APPEND | Left / Right, Home / End | Move within the current line or value |
| Prompt, CREATE, EDIT, APPEND | Backspace, Ctrl-U | Erase the previous character or clear the whole input |
| CREATE | Enter | Accept a field. On the empty new row, create the table |
| CREATE | Up / Down | Accept the current declaration and select another row |
| CREATE | Ctrl-D | Remove the selected field from the draft definition |
| CREATE | Ctrl-W | Accept the declaration and create the table |
| CREATE | Esc or type `CANCEL` and press Enter | Abandon the definition |
| BROWSE | Up / Down, Left / Right | Select a record or a field |
| BROWSE | Enter | Edit the selected record at this field |
| BROWSE, HELP | PgUp / PgDn, Home / End | Change pages or jump to the beginning or end |
| BROWSE, HELP | Esc or Q | Return to the prompt. BROWSE keeps the selected record current |
| EDIT, APPEND | Up / Down | Move to the previous or next field |
| EDIT, APPEND | Tab or Enter | Advance one field, wrapping after the last |
| EDIT, APPEND | Ctrl-W | Save the whole record. APPEND starts another draft |
| EDIT, APPEND | Esc | Discard the current draft and return to the caller |
| HELP | Up / Down | Scroll by one line |
| Paged output | Any key | Continue after 22 display lines |

In `BROWSE`, a star beside a record number marks a deleted row. A `>` at
the end of a cell indicates clipped text. Open the editor and use Home
and End to inspect a long value. Changing the indexed field may move the
record when you return to the browser.

## Command reference

| Command | Behaviour |
| --- | --- |
| `CREATE table` | Design the fields, then press Ctrl-W to create and open the table. Esc cancels. Existing files are protected. |
| `USE table`, `CLOSE` | Open an existing table for editing or close the active table. Close the current table before creating or opening another. |
| `BROWSE` | Browse records in the selected order. Enter edits the selected field and record. |
| `EDIT` | Edit the current record, starting at its first field. |
| `DISPLAY STRUCTURE` | Show the record count and each field's name, type, width and decimals. |
| `GO TOP`, `GO BOTTOM`, `GO n`, `SKIP [n]` | Move in the selected order. GO n always uses the physical record number, starting at one. SKIP defaults to one and accepts negative offsets. An out-of-range request preserves the current position. |
| `DISPLAY`, `LIST [FOR field = value]` | Print the current record or scan matching records. LIST preserves the current position. Deleted records remain visible with a star beside their number. |
| `APPEND` | Enter consecutive records. Ctrl-W saves one record and starts the next. Esc discards the current draft and returns to the prompt. |
| `APPEND BLANK`, `REPLACE field WITH value` | Append and select a blank record, or update one field in the current record. Each successful command writes its change immediately. |
| `DELETE`, `RECALL` | Set or clear the current record's deletion marker. Physical record numbers remain stable. |
| `LOCATE FOR field = value`, `CONTINUE` | Search from the first record, then from the next record after the current position. A match becomes current and is displayed. An unsuccessful search leaves the cursor just past the last record. |
| `INDEX ON field TO file` | Create or rebuild an ascending character, numeric or date index and attach it to the open table. A bare index name gets the extension `.NDX`. |
| `SET INDEX TO [file]` | Verify and attach an existing NDX. Omit the filename to flush and detach the current index. |
| `SET ORDER TO INDEX`, `SET ORDER TO NATURAL` | Choose index order or physical order for GO TOP, GO BOTTOM, SKIP, BROWSE and LIST. |
| `SEEK value` | Display the first physical record with that exact key. A miss leaves the cursor just past the last record. |
| `HELP [command]` | Browse the command reference or jump to a topic such as `HELP APPEND`. |
| `QUIT` | Close the table and leave DBUNK. End of input also closes the table. |

Field declarations take the forms `NAME C width`, `NAME N width [decimals]`,
`NAME D` and `NAME L`. Names begin with a letter and contain up to ten
letters, digits or underscores. DBF permits 128 fields and a 4,000-byte
record. The shell checks field widths before writing. Character comparisons
are case-sensitive and ignore trailing field padding. Quote values containing
spaces with matching single or double quotes. The other quote can appear
inside the value. An empty quoted value represents a blank field.

Numeric literals use an optional sign, digits and an optional fractional
part. DBUNK stores numbers at the declared scale and rejects excess precision.
Dates use YYYYMMDD and logical values use T, F, Y, N or ?. Searches compare
numeric values at the field's scale and treat Y/T and N/F as equivalent.

## Search and indexes

With `LEDGER` open, try these commands individually.

| Goal | Command | Result |
| --- | --- | --- |
| Find a fee | `LOCATE FOR FEE = 15` | Select and display the first matching physical record |
| Find another | `CONTINUE` | Resume after the current record. The example has no second match |
| Recover after a miss | `SKIP -1` | Select the last record in the active order |
| Show a subset | `LIST FOR NAME = ada` | Show matching rows without moving the cursor |
| Find a key | `SEEK ada` | Use the attached name index, even in natural order |
| Return to entry order | `SET ORDER TO NATURAL` | Keep the index attached for searches |
| Detach the index | `SET INDEX TO` | Flush pending changes and return to natural order |

`LOCATE` and `LIST FOR` accept a single equality test. Quote text containing
spaces at the prompt, for example `LOCATE FOR NAME = "Ada Jones"`. A
field value entered directly in a form needs no surrounding quotes.

One index can be attached at a time. Use `INDEX ON` to build or rebuild
a file and `SET INDEX TO filename` to reopen it. DBUNK maintains only the
attached index. Rebuild any detached index affected by later edits.
An index covers one character field of 1–100 bytes, a numeric field or a
date field. Logical, expression and unique indexes are unsupported.

Changing order preserves the current physical row. `GO n`, `LOCATE` and
`CONTINUE` always use physical record numbers. After a search miss,
`SKIP -1` selects the last row in the chosen order. Detaching the index
restores natural order.

## Data safety and recovery

- Back up your DBF before a batch of changes. Keep the table and index
  disks mounted until `CLOSE` finishes. A DBF write updates the file in
  place. Esc cancels an unsaved draft and cannot undo a saved record.
- `DELETE` marks the current row. It remains visible and searchable.
  Use `RECALL` on that row to clear the mark.
- If an edit is rejected, correct the highlighted value or press Esc.
  Check the field width, decimal places and calendar date. At the prompt,
  `DISPLAY STRUCTURE` shows the declarations.

| Message | What to do |
| --- | --- |
| `Open a table first` | Open an existing DBF with `USE` or define one with `CREATE` |
| `Record out of range` | Use `GO TOP` on a populated table or `APPEND` on an empty one |
| `No match` | Check case and spelling. Use `GO TOP` to resume from the beginning |
| `Set an index first` | Attach a matching NDX or create one with `INDEX ON` |
| `Invalid or stale NDX` | Check the table and index pairing before rebuilding |
| `Incomplete index` | Rebuild from the surviving DBF records using the steps below |
| `File I/O error` | Check drive, filename, free space and write access. Verify saved data before retrying |

### After an interruption

Make a backup first. Reopen the DBF and check `DISPLAY STRUCTURE` and
`LIST` before rebuilding. If the table cannot be read, recover the DBF
from backup. Rebuilding an index cannot restore lost records.

For the example ledger, start a fresh session and enter the following.

```text
USE LEDGER
INDEX ON NAME TO BYNAME
SEEK ada
CLOSE
```

If the old index header is unreadable, use a fresh filename such as
`INDEX ON NAME TO NEWNAME`. Use that filename next time you attach the index.

## Syntax and limits

The following grammar defines the interactive DBUNK dialect. Brackets mean
optional input, a vertical bar separates alternatives, and each production
consumes one complete console line. Keywords are written in capitals here.

```text
command   = CREATE table | USE table | CLOSE | QUIT | HELP [command]
          | BROWSE | EDIT
          | DISPLAY [STRUCTURE] | LIST [predicate]
          | GO (TOP | BOTTOM | positive) | SKIP [integer]
          | APPEND [BLANK] | REPLACE field WITH value | DELETE | RECALL
          | LOCATE predicate | CONTINUE
          | INDEX ON field TO index | SET INDEX TO [index] | SEEK value
          | SET ORDER TO (INDEX | NATURAL)
predicate = FOR field "=" value
fieldline = field C width | field N width [scale] | field D | field L
          | CANCEL | empty-line
```

- **Input.** The PDCurses prompt supports Backspace, Left, Right, Home and End.
  Esc or Ctrl-U clears the line. One line holds
  up to 255 bytes, including spaces and quotes. Quoting groups a token.
  Spaces or tabs delimit unquoted tokens. Spaces around `=` are optional.
  A quote at the start of a token requires a matching closing quote. A blank
  command does nothing. Ctrl-Z on an empty line exits. Extra arguments
  and unterminated quotes are errors.
- **Files.** A table is `[drive:]basename[.ext]`, with drives A through P,
  a basename of one to eight characters and a one- to three-character
  extension. Names use ASCII letters, digits, hyphens and underscores.
  Opening selects the first physical record when one exists. After CREATE
  the table is empty. Failed CREATE/USE leaves the shell available.
- **Numbers.** Navigation takes signed decimal integers with a magnitude
  up to 2147483647. GO takes a positive number. Numeric field literals
  have one or more digits before the optional decimal point. Width includes
  sign and decimal point. Character widths are 1–254; numeric widths are
  1–20. Scale defaults to zero. A positive scale must leave room for a
  digit and the point. Leading zeros, plus signs and negative zero are
  normalised. An unrepresentable literal is an error. Empty numeric fields
  are distinct from zero.
- **Fields.** Field names are unique within each new table. Dates accept
  valid Gregorian dates from year 0001 through 9999. Logical input ignores
  case. Character data retains its byte values and leading spaces.
  Use EDIT for values that fit the field but would make a REPLACE command
  too long.
- **State.** DISPLAY, REPLACE, DELETE and RECALL require a current record.
  GO and SKIP count marked records. LIST scans from the start and preserves
  both cursor and search. LOCATE remembers one typed equality predicate
  until another LOCATE or CLOSE. CONTINUE requires that saved predicate.
  After a failed search, SKIP -1 reaches the last record of a nonempty
  table. APPEND selects the new record.
- **Errors.** A diagnostic begins with `?`. Syntax, width, type and record
  number errors leave the table data intact. An invalid schema line may be
  re-entered. An empty schema cannot create a table. Filesystem failures
  are reported. The DBF library writes records in place.

## Index implementation notes

Character keys compare as unsigned, case-sensitive bytes
padded to the field width. Numeric and date keys use little-endian IEEE
binary64. Dates encode Gregorian Julian day numbers, with 2000-01-01 at
2451545. DBUNK computes the bytes using integer arithmetic on the 8086.

Keys sort in ascending order, with physical record numbers breaking ties.
Blank numbers sort with zero. Very precise decimal values may round to the
same binary key. `SEEK` checks the original field at its declared scale
within that group, so `SEEK ""` and `SEEK 0` remain distinct. Deleted rows
retain their entries.

DBUNK rejects duplicate field names on open, including case variants.
Imported character fields and keys may have trailing NUL padding. A NUL
followed by more data makes the value ambiguous and raises an error.

Use exclusive access to both files. On attachment DBUNK walks the tree once,
checking the ordering, branch boundaries and each entry against the open
DBF. A failed attachment preserves the previous index. Subsequent seeks
check the index header and file extent, follow the path to the key and
verify the matching DBF row before moving the cursor. Keep both disks
mounted throughout the session. NDX headers have no unique table identity.
Building uses two page buffers, a four-page cache and a bounded path stack,
independent of the number of records.

Before an append or indexed-field edit, DBUNK marks the index incomplete
on disk. It remembers one pending row and its original key. Repeated edits
to the same row share a single update. For example, `APPEND BLANK` followed
by `REPLACE` inserts only the final key. Editing another indexed row,
seeking, traversing in index order, switching indexes, detaching or closing
flushes the pending change.

DBUNK updates the affected leaves and branch keys, splitting full pages
as needed. Duplicate keys retain physical record order. If removing a key
would empty a non-root leaf, DBUNK rebuilds the tree from the DBF. A failed
page update also triggers a rebuild on the next flush. The root becomes
visible again only after DBUNK has written the cached pages and closed the
page writer.

A failed attempt to mark the index prevents that DBF edit.

## Build and tests

Run `make libraries` in the repository root once to build the DBF and PDCurses
archives that DBUNK links. Then build with `make` and run the targeted command and
file-content tests with `make test`.
The production console uses PDCurses exclusively. Automated command tests
link the same command and database objects with `stream.c` as `DBTEST.CMD`
for redirected input and plain-text assertions. Only DBUNK ships.
Run `make test-pce` for keyboard and persistence checks of the production
binary on disposable CP/M-86 1.1 and Concurrent CP/M-86 3.1 disks.

DBUNK and the DBF library use the MIT license. PDCurses is in the public domain.
See [LICENSE.md](LICENSE.md).

### Source layout

| Files | Responsibility |
| --- | --- |
| `dbunk.c` | Console dialogue and command dispatch |
| `screen.c` | PDCurses session, prompt, paging and shared editing keys |
| `design.c` | Interactive table definition |
| `help.c` | Command reference and topic lookup |
| `browse.c` | Record pages and column selection |
| `edit.c` | Edit and append forms, draft validation, save and cancel |
| `stream.c` | Redirected test console |
| `syntax.c` | Tokenisation, command numbers and schema declarations |
| `field.c` | Fixed-width DBF reads and typed literal conversion |
| `table.c` | Work-area cursor, physical scans and DBF edits |
| `ndxkey.c` | Encode typed keys and retain exact values for lookup |
| `ndx.c` | Attach, verify, invalidate and rebuild an index for a DBF field |
| `ndxtree.c` | 512-byte NDX pages, tree descent, splits and ordered traversal |

The NDX routines were written for DBUNK from published format descriptions.
The test fixture `fixtures/names.ndx` was generated with xBaseJ 20091203.
It indexes 120 rows of a single 11-byte field named `NAME`. Row `i + 1`
contains `K` followed by the three-digit value of `(i * 29) % 60`. The
fixture exercises NUL padding and duplicates across page boundaries.
The build and regression suite run without xBaseJ.
[NDX format description](https://pic.hallikainen.org/techref/language/dbase/ndxs.htm)
and [Xbase NDX reference](https://sources.debian.org/data/main/libx/libxbase/2.0.0-8.3/html/xbase_c6.html).
