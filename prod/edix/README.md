# EDIX for CP/M-86 and DOS 1.x

Run `EDIX [filename]` on a CP/M-86 VT52 console or an IBM PC-compatible DOS text console. A missing filename starts an
untitled document. A named file that does not exist starts empty. Use `EDIX /?`
for command-line help. Both builds accept drive-qualified names such as
`B:NOTES.TXT`. CP/M also accepts a user area from 0 to 15, as in
`3/B:NOTES.TXT`. DOS 1.x uses ASCII 8.3 filenames.

EDIX descends from Salvatore Sanfilippo’s Kilo and the MS-DOS EDIT port.
Its text model, editing commands and viewport are maintained in parallel with
[DOS EDIT](https://github.com/tsupplis/msdos40-hacking/tree/main/edit).
The two programs build independently.

## Editing

| Action | EDIT | EDIX |
| --- | --- | --- |
| Move by character or wrapped row | Arrows | Arrows |
| Start / end of logical line | Home / End | Home / End |
| Page up / down | PgUp / PgDn | PgUp / PgDn or Ctrl-J for down |
| **Go to line** | Ctrl-G | Ctrl-G |
| **Previous / next word** | Ctrl-Left / Ctrl-Right | Alt-B / Alt-F on CP/M, Ctrl-Left / Ctrl-Right on BIOS consoles |
| **Toggle insert / overwrite** | Ins or Ctrl-K | Ins or Ctrl-K |
| Split line / type tab | Enter / Tab | Enter / Tab |
| Delete left / at cursor | Backspace / Del | Backspace / Del |
| Select | Hold Shift while moving | Ctrl-B, then move |
| Clear selection | Esc | Esc or Ctrl-B |
| Copy / cut / paste | Ctrl-C / Ctrl-X / Ctrl-V | Ctrl-C / Ctrl-X / Ctrl-V |
| Undo up to five edits | Ctrl-Z | Ctrl-Z |
| Find / find ignoring case | Ctrl-F / Ctrl-D | Ctrl-F / Ctrl-D |
| Next / previous match | Ctrl-N / Ctrl-P | Ctrl-N / Ctrl-P |
| Replace all / ignore case | Ctrl-R / Ctrl-T | Ctrl-R / Ctrl-T |
| **Review replacements** | Ctrl-W | Ctrl-W |
| Toggle case in a search pattern | Ctrl-S | Ctrl-S |
| Cancel Find, Replace or Go | Esc or Ctrl-Q | Esc or Ctrl-Q |
| Open / save / save as | Ctrl-O / Ctrl-S / Ctrl-A | Ctrl-O / Ctrl-S / Ctrl-A |
| Help | F1 | F1 or Ctrl-L |
| Quit, twice to discard unsaved changes | Ctrl-Q | Ctrl-Q |

**Navigation and typing.** Ctrl-G takes a line number starting at 1.
Screen wraps do not count as lines. Word movement treats letters, digits,
underscores and bytes above 127 as word characters. In OVR mode, typing
replaces one byte or appends at the end of a line. Enter still splits the
line. Typing, Enter or paste replaces selected text in either mode.
The clipboard and typing mode survive opening another file.

**Undo.** Uninterrupted typing is one edit. So is a run of Backspace or of
Del within a line. Moving the caret, changing the selection, saving or using
another command starts a new one.

**Search.** EDIT starts in exact mode and uses the DOS uppercase table for
case-insensitive matches. EDIX starts in ASCII ignore-case mode. Ctrl-S
while entering a pattern changes the case preference for subsequent searches
and replacements. Arrows or Ctrl-N / Ctrl-P visit hits in Find. Enter accepts
a hit. EDIT leaves the caret at its start and EDIX selects the text. After
accepting, Ctrl-N / Ctrl-P repeat the search with wraparound. Esc or Ctrl-Q
cancels the preview and restores the original position and selection.

**Replacement.** Enter the search text, then the replacement. Leave the
replacement empty to delete matches. Ctrl-R and Ctrl-T replace all at once.
Ctrl-W reviews changes from the start of the file. Press Y to replace,
N to skip or A to replace this and all remaining matches. Esc or Ctrl-Q
discards the entire review, including earlier Y answers. One undo reverses
the completed set. Search and replacement fields each hold 64 bytes.

**EDIX shortcuts.** Ctrl-G now opens Go to line. Ctrl-L opens Help in
the document and prompts. F1 or Esc closes Help. Enter in an empty Find
field reuses the last search. Ctrl-Q in a search returns to editing.

On single-user IBM PC CP/M-86, EDIX reads the BIOS keyboard. On Concurrent
systems it reads the active BDOS console. With a reported level of 3.0 or
later, EDIX disables function-key expansion on entry and enables it on exit.
On earlier Concurrent consoles, End and F1 depend on the terminal mapping.
In expanded mode EDIX interprets 08h as Backspace and 7Fh as Delete.
CP/M uses a 24-row VT52 display. Alt-B and Alt-F move to the previous
and next word on both single-user and Concurrent CP/M.
Single-user CP/M also accepts Ctrl-Left and Ctrl-Right. Concurrent CP/M
reserves Ctrl-keypad combinations for its virtual consoles.

On DOS, EDIX reads the IBM BIOS keyboard (INT 16h) and draws on the active
BIOS text page (INT 10h). The DOS build uses 25 rows and keeps the same
editing keys, including F1 for help.

## Files and recovery

Saving uses CRLF for each entered line break and preserves a missing final newline.
EDIX reads through the first Ctrl-Z or the recorded end of file. Embedded NUL
before that point rejects the load. The message gives the reason. A failed Open preserves the document and
its undo history. On exact-length kernels, EDIX reads and writes the byte count
of the final 128-byte record. An existing text terminator is preserved. On
record-only CP/M systems the editor writes Ctrl-Z and leaves the runtime's padding.
DOS stores the exact byte length and needs no final-record padding.

Text, undo and clipboard share one 64 KiB data segment. Under emu2 the CP/M
build loads up to 600 lines of 78 bytes or 1,279 lines of 30 bytes.

Saving finishes a same-drive temporary before renaming the original. EDIX
replaces the document's own file without asking, and does not check whether
another program changed it. If the name given to Save As or to a new document
exists, press Ctrl-S again to replace that file. Any edit or undo counts as an
unsaved change until the next save.

Ctrl-C always means Copy. Disk errors depend on the system.

| System | Ctrl-C | Disk error while editing |
| --- | --- | --- |
| DOS 1.x and later | Ignored by DOS, BREAK restored on exit | Reported by EDIX, the document stays open |
| Concurrent CP/M | Interception disabled for this process | Returned to EDIX, the document stays open |
| CP/M-86 | Not checked by the calls EDIX uses | BDOS prints `Bdos Err On` and can end EDIX |

## Building and maintaining the ports

`make` builds both binaries with Aztec C. Use `make edix.cmd` for CP/M-86 or
`make edix.com` for DOS 1.x. `make test` exercises the CP/M editor and runs
the transactional save diagnostics against both runtimes under emu2.
`make test-build` builds the diagnostics in `tests/work/`. The file tests
substitute allocator and stream calls at compile time. The key tests supply
console reads and a BDOS version at link time. Neither uses private editor state.

`make bench` measures both formats under emu2. The benchmark links production
editing and file objects without the commands, display or fault injectors.
Each workload opens a 1 KiB line, then appends 6,000 bytes, runs 6,000
insert/undo pairs in the middle or runs 30 pairs of reverse searches (hit
and miss). The median of five runs after one warm-up includes startup and
file loading. Timings are optional and have no pass threshold.

From the repository root, run `make test-edix-pce` to exercise the production
binaries with PCE, mtools and cpmtools. It boots a temporary copy of
`ref/pcdos-1.1.img`, checks F1 help, word movement, overwrite, review and undo, saves, quits to
DOS and checks the exact bytes on the floppy. It also saves to a
write-protected disk under DOS and Concurrent CP/M, and presses Ctrl-C during
Concurrent CP/M screen output.

The following files are mirrored as ordinary source in both editor directories.

| File | Responsibility |
| --- | --- |
| edcore.c | Rows, caret, selection, clipboard, undo, search and replacement |
| edview.c | Wrapped layout, movement and painting |
| edcmd.c | Interactive commands, prompts, viewport and overwrite confirmation |
| docfile.c | Loading, overwrite confirmation and transactional saving |
| edcore.h, edview.h, edcmd.h, docfile.h | Interfaces of the document, view, commands and file layer |
| fsave.h | Storage operations each platform implements for docfile.c |
| screen.h | Console input and drawing interface |
| tests/bench.c, tests/bench.py | Editing workloads and emu2 timings |
| tests/testfile.c, tests/testplat.h | File and editing cases with injected failures. Each port has its own testplat.c |

Port a common change to both copies and test each checkout with its own tools.
To check alignment, run `diff` or `cmp` on each pair of files. Neither build
reads the other checkout. Local code in edix.c and profile.h supplies the
entry point, help and key conventions. edkeys.c maps keys for both EDIX builds.
The linker selects screen.c for CP/M and bios.c for DOS. fsave.c implements
the storage operations for both systems on top of fsplat.h.
filelen.c and bdosver.asm supply the CP/M file operations. dosfile.c
supplies DOS filename validation, length checks and same-drive FCB rename.
dosguard.asm handles DOS Ctrl-C and critical errors during the session.
memchr.asm replaces the Aztec routine, which searches the wrong segment
after a CP/M-86 1.1 file call.

The BSD two-clause license and original Kilo attribution are in LICENSE.md.

## Following an edit through the source

Consider pressing Backspace at the start of the second line of a file.

1. `applyEdit` in [edcmd.c](edcmd.c) maps Backspace to `EDIT_ERASE_LEFT`.
   With an empty selection, `editText` in [edcore.c](edcore.c) extends
   the range to the end of the preceding line. This selects exactly the
   stored line break.
2. The undo entry captures that break, the caret and the selection.
   `joinRows` gets space for the joined text
   before removing the second row. If the allocation fails, both rows and
   the existing undo history survive. After a successful join, undo can
   reinsert the break at the join and restore the old caret.
3. On the next refresh, `editorRefreshScreen` converts file-byte offsets
   into display columns and wrapped rows. A tab occupies one stored byte
   but can cover up to eight cells. A visual wrap has no stored break to
   delete. The renderer passes complete display rows to `screenLine` and
   finishes the frame with `screenCursor`. See [edview.c](edview.c) and
   [screen.h](screen.h).

**Typing and splitting.** The core tracks spare space for one line. Repeated
typing grows it in 16-byte steps with an exact-size retry if memory is tight.
Uninterrupted typing shares one undo entry. Undoing it needs no allocation,
unless it replaced a selection. A run of Backspace or Delete also shares an
entry, which holds the removed bytes. Immediate undo reuses the shortened row.
If a later edit replaced that row, undo may need to grow it and can be
retried after an allocation failure. A split copies
the shorter half so a tiny prefix does not retain a long line's allocation.

**Opening another file.** `editorOpen` checks the filename using the
platform's rules, then stages rows and disk metadata in
[docfile.c](docfile.c). A failed load frees only the staged rows.
`installDocument` in [edcore.c](edcore.c) takes ownership on success,
resets undo and preserves the clipboard. Save As adopts the new name and
clears the dirty flag only after the replacement succeeds.

**Tracing a CP/M save.** If the final record looks padded or truncated,
start with `fs_length` and `fs_setlength`. On a kernel with byte-count
support, the directory records the used bytes in the last 128-byte record.
A count of zero in a nonempty file means the record is full. On a
record-only kernel, the text reader stops at Ctrl-Z. EDIX closes the new file, sets its length, then
reads it back before trying to replace the original. A read error or a
wrong length fails the save. If
rollback fails, the status line names both the old and edited copies. See [filelen.c](filelen.c),
[docfile.c](docfile.c) and [fsave.c](fsave.c).

**Tracing a CP/M key or redraw.** Start in `screenOpen` to see which
keyboard encoding the console supplies. `screenReadKey` decodes it, then the
command loop interprets context-sensitive keys such as Ctrl-Q.
For a missing or scrolling Help title, count one title, 22 bindings and one
footer. The editor uses rows 1–24, and disables terminal auto-wrap while
painting the bottom-right cell. The queued-key diagnostic exercises input
translation separately from the executable's redraw checks.
See [screen.c](screen.c), [edix.c](edix.c), [testkeys.c](testkeys.c)
and [test-file.py](test-file.py).
