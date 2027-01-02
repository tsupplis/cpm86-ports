# Sweep for CP/M-86

Run `SWEEP` to browse the current drive and user area one file at a time. Use
`SWEEP B3:*.TXT` for text files on drive B in user area 3. Commands take one
keystroke at the file prompt. The command menu appears on startup and with
`?`. Press **N**, type **B:**, then press **Enter** to change drives, even if
the current directory is empty. Running `B:SWEEP` starts the program on B
and browses the current drive. Use `B:SWEEP B:` to start browsing B.

Stepping through files prints four entries per 80-column line. Filenames,
attribute flags and prompts each have fixed columns. The cursor follows the
current file at the rightmost `>`, which disappears when a command is entered. An asterisk marks a tagged file. R, S and H
after a name mean read-only, system and hidden. A dash in each position
means that attribute is clear. Commands that ask for input
or display a result start a fresh line. If the prompt says `(system/hidden only)`,
press **O** to see those files.

| Key | Action |
| --- | --- |
| Space or Enter / B | Next / previous visible file in alphabetical order, wrapping at either end. |
| J / G | Jump ahead 22 files / go to the first file matching a mask. |
| N | Change drive, user or mask. A mask alone uses the current area. |
| O | Toggle normal files and all files, including system and FAT hidden files. |
| T / U | Tag / untag the current file, show the tagged count and allocated KiB, then advance. |
| C / M | Copy the current file / all tagged files to another drive or user area. |
| R / D or Ctrl-D | Rename to an unused 8.3 name / delete after confirmation. |
| L / S | Show the current file's length and allocation / free KiB on the browsed drive. |
| V | View text. At the page prompt, Space advances one line, Enter a page, and Q or Ctrl-C stops. |
| P / Y | Send text to the CP/M list / punch device. Ctrl-Z marks the end of text. |
| ? or H / X or Esc | Show commands / return to the operating system. |

During long text output to the console, printer or punch, press a key to stop.
At the view page prompt, use the paging keys shown above.

For example, start with `SWEEP A:*.DAT`, press T at each file to copy, then M.
Enter `B:` at the destination prompt. On CP/M media, `B3:` selects user 3.
On FAT media the user numbers share the same directory. Spaces inside an 8.3
name are significant. At the directory prompt, `AB CD.DAT` selects that exact file.
Opening a new directory or mask clears the old tags. Toggling visibility
preserves them.

### Copies and recovery

Sweep reads binary data through the file length, including any Ctrl-Z inside
the file. CP/M-86 1.1 exposes whole 128-byte records. Kernels with last-record
byte counts also preserve a partial final record. The allocated space includes
the unused part of the last allocation block.

Sweep checks the destination's read-only flag before prompting. It writes a
temporary file in the destination area, closes it, and rereads it to compare
the length and CRC-32. Immediately before installation it checks the source
again. After installation it rereads the final filename before releasing the
backup. If that check fails, Sweep keeps the suspect copy under a recovery
name and attempts to restore the previous destination. These checks do not
lock either file against concurrent edits.

A successful copy preserves the supported CP/M user and type attributes,
including read-only, system and archive status. On FAT media, preserving
HIDDEN requires a kernel with the masked FAT attribute service. The bundled
Concurrent DOS 4.1 provides it. On the bundled 3.2 and 6.2 systems, or
when copying a hidden file to CP/M media, Sweep reports that the destination
cannot preserve the attributes, leaves the destination untouched, and counts
the copy as a failure. Only a declined replacement counts as skipped.

For a replacement, Sweep verifies that the file moved aside is the one you
approved. If installation fails, the command reports the recovery filenames.
During a tagged copy each file gets its own result, and the summary counts
copies, skips and failures.

### Building and testing

Run `make` here to build `SWEEP.CMD` with Aztec C and the repository's
`util.lib`. Run `make test` for the emu2 command tests. From the repository
root, `make test-sweep-pce` boots the five bundled operating systems on
disposable images and checks copied data outside the guest. The distribution
places Sweep on `system-1.img`.

`sweep.c` handles commands and copy messages. `names.c` owns the 8.3
filename and mask rules used by the browser and disk backend. `browse.c`
owns the sorted directory snapshot, selection and tags. `disk.c` sends the
mask to BDOS before allocating the snapshot. `console.c` handles text I/O.
`display.c` formats the menu and file prompts.

`copy.c` coordinates source validation and copying. `fsave.c` handles
checksums, temporary names and rollback. `attrs.c` translates the file flags
and checks kernel capabilities. `filelen.c` and `bdosver.asm` handle the
last-record conventions. `crc32.asm` is a link to [common/](../../common/).
