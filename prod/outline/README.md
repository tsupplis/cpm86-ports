# Outline

Outline is a full-screen outliner for CP/M-86 and Concurrent DOS. It uses
an 80-column, 24-row console. Run `OUTLINE` to start a new document or
`OUTLINE B:PLAN.OTL` to open an existing one. Press `?` for help.

Run `OUTLINE DEMO.OTL` from `prod.zip` or `prod-2.img` to explore a
computer museum's opening weekend. Press **F**, type `workshop` and
press Enter to reveal a note inside the folded Saturday programme.

## Try a project plan

1. Press **H**, type `Plan` and press Enter. Press **A** to add `Research`
   under Plan. Press **A** again to add `Books` under Research.
2. Press **N** and enter `Read chapter 2`. Press **K** twice to return to
   Research, then **Space** to collapse it.
3. Press **H** and enter `Draft`. Press **K** to select Research and **D**
   to move it below Draft. Books and its note move with Research.
4. Press **S** and enter `PLAN.OTL`. Quit with **Q**, then run
   `OUTLINE PLAN.OTL`. Research should still be collapsed.
5. Press **E** and enter a new name such as `PLAN.TXT`. The text file
   includes everything, even the hidden note.

```text
Plan
  Draft
  Research
    Books
      - Read chapter 2
```

Press **F** and enter `chapter` to reveal the note in the outline.

## Keyboard reference

Commands accept either case. In a prompt, use Left, Right, Home, End,
Backspace and Delete to edit. Enter accepts the text and Esc cancels.

| Keys | Action |
| --- | --- |
| Up / K, Down / J | Visit the previous or next visible item |
| PgUp, PgDn | Move one screen |
| Home, End | Select the first or last visible item |
| Left, Right | Close a branch or climb to its parent, open a branch or enter its first child |
| Space | Toggle the current branch |
| Minus, Plus | Collapse or expand all branches |
| F, G | Find text, repeat the search. Search ignores case, visits hidden items and wraps |
| H | Insert a heading after this branch at the same level |
| A | Append a child heading to the selected heading |
| N | Append a note to a heading or insert another note after the selected note |
| Enter | Edit the selected heading or note |
| P | Promote the branch, placing it after its parent and all remaining children |
| T or Tab | Make the branch the last child of the preceding sibling heading |
| U, D | Move the branch up or down among siblings |
| C | Duplicate the entire branch and select the copy |
| X | Delete the branch after confirmation with Y |
| Z | Undo the last text or structural edit, including a deletion |
| O | Open an existing outline after saving any changes |
| S, W | Save the outline, save under a new name |
| E | Export all items to a new text file |
| Q | Quit. Confirm with Y to discard unsaved changes |

A **+** marks a collapsed heading, **-** an open branch, **.** a heading
without children and **|** a note. If a row ends in **>**, read the full
entry below the outline. The counter includes hidden items. An asterisk
marks unsaved edits. Folding alone does not set it. Press **S** explicitly
to keep the current folds.

## Files and limits

Use CP/M 8.3 names with an optional drive and an explicit extension.
Save keeps the hierarchy in `.OTL`. Export writes `.TXT` for EDIX with
two spaces per level and a dash before notes. Export leaves the current
document and its unsaved status unchanged.

Only **S** can replace the current outline. **W** requires a different,
unused name. If it changed on disk, use
**W** to save a separate copy. Leave enough free space on the destination
drive for a temporary copy. A failed open leaves the current outline intact.

If a replacement fails, note the recovery names on the status line before
pressing another key. The edited copy and any displaced original have
separate names. A successful save can also leave the previous version
on disk if cleanup fails. Rename a recovered outline to an unused `.OTL`
name before opening it.

A document holds 200 entries across 10 levels. Each entry holds up to
70 printable ASCII characters. Use consecutive notes for longer passages.
Notes need a parent heading and cannot have children. Undo holds one edit.
Opening another file clears undo.

The native text format starts with `OUTLINE 1` and ends with `END` on
its own line. Each entry starts with H (heading), C (collapsed heading)
or N (note), a depth digit from 0 to 9, then one space and the text.
A branch includes every following entry up to the next entry at the
same or a shallower depth.

## Development

Run `make` here to build `outline.cmd` with Aztec C and the repository's
conio utilities. Run `make test` for the emulator checks.

`tree.c` handles document order, visibility and search. `change.c` validates
edits before taking the undo snapshot. `files.c` reads and writes documents
using the file replacement routines in `fsave.c`. The command loop in
`outline.c` connects these modules to the display, prompts and keyboard
in `screen.c`, `editor.c` and `keys.c`. `paint.c` sends only changed
columns to the terminal. `editor.c`, `fsave.c`, `keys.c` and `paint.c` are
links to [common/](../common/).
