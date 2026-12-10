# EDIX for CP/M-86

Run `EDIX [filename]` on an 80-column VT52 console. A missing filename starts an
untitled document. A named file that does not exist starts empty. Use `EDIX /?`
for command-line help. A filename can include a CP/M user area and drive,
for example `3/B:NOTES.TXT` (user areas 0–15).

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
CP/M-86 and Concurrent DOS, it reads the active BDOS console, temporarily
disables programmable function-key expansion, and enables it again on exit.
The display uses BDOS on both paths.

## Files and recovery

EDIX reads through the first Ctrl-Z or the recorded end of file. Embedded NUL
before that point rejects the load. A failed Open preserves the document and
its undo history. On exact-length kernels, EDIX reads and writes the byte count
of the final 128-byte record. An existing text terminator is preserved. On
record-only systems the editor writes Ctrl-Z and leaves the runtime's padding.

Saving finishes a same-drive temporary before renaming the original. If the
destination changed on disk, EDIX names the recovery copy and asks for a second
Ctrl-S to overwrite that version. Another change requires another confirmation.

## Building and maintaining the ports

`make` builds EDIX.CMD with Aztec C. `make test` exercises the executable and
the diagnostic builds under emu2.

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
entry point, help and key conventions. screen.c owns VT52 I/O. docfile.c,
fsave.c, filelen.c and bdosver.asm implement CP/M file handling.

The BSD two-clause license and original Kilo attribution are in LICENSE.md.
