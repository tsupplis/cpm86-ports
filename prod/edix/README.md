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

| Keys | Action |
| --- | --- |
| Arrows, Home, End, PgUp, PgDn | Move by character, display row, logical line boundary or screen |
| Enter, Tab | Split the line or insert a tab |
| Backspace or DEL, Ctrl-E | Delete before or at the cursor |
| Ctrl-B, then movement | Start or extend a selection. Ctrl-B again or Esc clears it |
| Ctrl-C, Ctrl-X, Ctrl-V | Copy, cut or paste. Typing, Enter or paste replaces selected text |
| Ctrl-U | Undo up to five edits. Replace-all counts as one edit |
| Ctrl-F, Ctrl-D | Find and select a match. Ctrl-D starts a case-insensitive Find |
| Arrows in Find, Enter, Esc | Visit occurrences, accept a match or restore the starting position |
| Ctrl-N, Ctrl-P | Repeat the last search forward or backward, wrapping at either end |
| Ctrl-R, Ctrl-T | Replace all literal matches. Ctrl-T starts a case-insensitive Replace |
| Ctrl-O, Ctrl-S, Ctrl-A | Open, save or save under another name |
| F1 | Open or close quick help while editing or entering a filename, search or replacement. Esc also closes help |
| Ctrl-G, Ctrl-L | Alternative help keys in the document (Ctrl-G) and in Find or Replace (Ctrl-L) |
| Ctrl-Q | Quit. Repeat to discard unsaved changes |

Find and Replace All start with ASCII case-insensitive matching. Press Ctrl-S in
the search-text field to toggle exact case for subsequent searches and replacements.
Enter in an empty Find field reuses the last search. Ctrl-G, Ctrl-Q or Esc
cancels either prompt. A found match becomes the selection; type to replace it.

Search and replacement fields hold 64 bytes. An empty replacement deletes matches.
Long lines wrap on screen. Saving writes CRLF for each entered line break and
preserves a missing final newline. The clipboard survives opening another file.

On single-user IBM PC CP/M-86, EDIX reads the BIOS keyboard. On Concurrent
systems it reads the active BDOS console. With a reported level of 3.0 or
later, EDIX disables function-key expansion on entry and enables it on exit.
Earlier Concurrent consoles supply expanded key sequences, so F1 depends on
the console mapping. Ctrl-G in the document and Ctrl-L in Find or Replace
also open help. CP/M display output uses the 24-row VT52 console.

On DOS, EDIX reads the IBM BIOS keyboard (INT 16h) and draws on the active
BIOS text page (INT 10h). The DOS build uses 25 rows and keeps the same
editing keys, including F1 for help.

## Files and recovery

EDIX reads through the first Ctrl-Z or the recorded end of file. Embedded NUL
before that point rejects the load. A failed Open preserves the document and
its undo history. On exact-length kernels, EDIX reads and writes the byte count
of the final 128-byte record. An existing text terminator is preserved. On
record-only CP/M systems the editor writes Ctrl-Z and leaves the runtime's padding.
DOS stores the exact byte length and needs no final-record padding.

Saving finishes a same-drive temporary before renaming the original. If the
destination changed on disk, EDIX names the recovery copy and asks for a second
Ctrl-S to overwrite that version. Another change requires another confirmation.

## Building and maintaining the ports

`make` builds both binaries with Aztec C. Use `make edix.cmd` for CP/M-86 or
`make edix.com` for DOS 1.x. `make test` exercises the CP/M editor and runs
the transactional save diagnostics against both runtimes under emu2.

From the repository root, run `make test-edix-pce` to exercise the production
DOS binary with PCE and mtools. It boots a temporary copy of
`ref/pcdos-1.1.img`, opens and closes F1 help, edits a file, saves, quits to
DOS and checks the exact bytes on the floppy.

The following files are mirrored as ordinary source in both editor directories.

| File | Responsibility |
| --- | --- |
| edcore.c | Rows, clipboard ownership, undo, search, replacement and viewport |
| edcmd.c | Interactive commands, prompts and document switching |
| editor.h | Document state and editor interfaces |
| screen.h | Console input and drawing interface |

Port a common change to both copies and test each checkout with its own tools.
To check alignment, run `diff` or `cmp` on each pair of files. Neither build
reads the other checkout. Local code in edix.c and profile.h supplies the
entry point, help and key conventions. edkeys.c maps keys for both EDIX builds.
The linker selects screen.c for CP/M and bios.c for DOS. docfile.c and
fsave.c implement document loading and transactional saving on both systems.
filelen.c and bdosver.asm supply the CP/M file operations. dosfile.c
supplies DOS filename validation, length checks and same-drive FCB rename.

The BSD two-clause license and original Kilo attribution are in LICENSE.md.

## Following an edit through the source

Consider pressing Backspace at the start of the second line of a file.

1. `editorLoop` reads a logical key and asks `selected()` for the affected
   range. With no selection, both ends are at the caret. For Backspace,
   `applyEdit` extends the start to the end of the preceding line. This
   selects exactly the stored line break. See [edcmd.c](edcmd.c) and
   [edcore.c](edcore.c).
2. The undo entry captures that break, the caret, the selection and the
   previous dirty flag. `editorDelete` gets space for the joined text
   before removing the second row. If the allocation fails, both rows and
   the existing undo history survive. After a successful join, undo can
   reinsert the break at the join and restore the old caret.
3. On the next refresh, `editorRefreshScreen` converts file-byte offsets
   into display columns and wrapped rows. A tab occupies one stored byte
   but can cover up to eight cells. A visual wrap has no stored break to
   delete. The renderer passes complete display rows to `screenLine` and
   finishes the frame with `screenCursor`. See [editor.h](editor.h) and
   [screen.h](screen.h).

**Opening another file.** `openDocument` keeps the old row table alive
while `editorOpen` builds the new one. On failure it frees the partial load
and restores the old state. On success it frees the old rows and discards
their undo records. The clipboard owns its text separately and survives
the switch. See [edcmd.c](edcmd.c) and [docfile.c](docfile.c).

**Tracing a CP/M save.** If the final record looks padded or truncated,
start with `fs_length` and `fs_setlength`. On a kernel with byte-count
support, the directory records the used bytes in the last 128-byte record.
A count of zero in a nonempty file means the record is full. On a
record-only kernel, the text reader stops at Ctrl-Z and the disk fingerprint
still includes the tail. EDIX closes the new file and sets its length
before trying to replace the original. A conflict leaves the completed
temporary on disk and reports its name. See [filelen.c](filelen.c),
[docfile.c](docfile.c) and [fsave.c](fsave.c).

**Tracing a CP/M key or redraw.** Start in `screenOpen` to see which
keyboard encoding the console supplies. `screenReadKey` decodes it, then the
document or prompt reader interprets context-sensitive keys such as Ctrl-G.
For a missing or scrolling Help title, count one title, 22 bindings and one
footer. The editor uses rows 1–24, and disables terminal auto-wrap while
painting the bottom-right cell. The queued-key diagnostic exercises input
translation separately from the executable's redraw checks.
See [screen.c](screen.c), [edix.c](edix.c), [testkeys.c](testkeys.c)
and [test-file.py](test-file.py).
