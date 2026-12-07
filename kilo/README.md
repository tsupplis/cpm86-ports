Kilo
===

Kilo is a small text editor in less than 1K lines of code (counted with cloc).

A screencast is available here: https://asciinema.org/a/90r2i9bq8po03nazhqtsifksb

Usage: kilo `<filename>`

Long lines wrap at the screen edge. Up, Down and paging move by display rows.
Home and End move to the ends of the file line. Screen wrapping preserves file line breaks.

Keys:

    CTRL-B: Start or cancel a selection; use navigation keys to extend it
    CTRL-C: Copy selected text
    CTRL-X: Cut selected text
    CTRL-V: Paste at the cursor or replace the selection
    CTRL-S: Save
    CTRL-Q: Quit
    CTRL-F: Find string in file (ESC to exit search, arrows to navigate)

The clipboard lasts until Kilo exits. Typing or pressing Enter replaces selected text.

On CP/M-86, Kilo reads text through the first Ctrl-Z and rejects embedded
NUL bytes before it. Saving an unchanged existing file leaves it alone.
If the destination has appeared, disappeared, or changed since the last
open or save, Kilo keeps your edits in memory and shows the name of a
same-drive temporary file containing your edited copy.

Kilo does not depend on any library (not even curses). It uses fairly standard
VT100 (and similar terminals) escape sequences. The project is in alpha
stage and was written in just a few hours taking code from my other two
projects, load81 and linenoise.

People are encouraged to use it as a starting point to write other editors
or command line interfaces that are more advanced than the usual REPL
style CLI.

Kilo was written by Salvatore Sanfilippo aka antirez and is released
under the BSD 2 clause license.
