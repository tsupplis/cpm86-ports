/* The menu and browsing transcript use printable ASCII on an 80-column
 * console. No cursor addressing is required, including on virtual consoles. */
#include <stdio.h>
#include "sweep.h"

/* Share the tab stops between commands and the file-mark legend. The
 * longest first field is "Space/Enter - Next"; no row reaches column 80. */
static void menu_row(const char *a, const char *b, const char *c, const char *d)
{
    printf("%-18s | %-17s | %-17s | %s\n", a, b, c, d);
}

void display_help(void)
{
    puts("                         SWEEP  -  File manager");
    puts("Command:");
    menu_row("N - Change drive", "C - Copy file",   "T - Tag file",    "V - View text");
    menu_row("O - Normal/all",   "M - Copy tagged", "U - Untag file",  "P - Print text");
    menu_row("G - Go to mask",   "R - Rename file", "L - File length", "Y - Punch text");
    menu_row("J - Jump 22",      "D - Delete file", "S - Free space",  "X - Exit to CP/M");
    menu_row("Space/Enter - Next", "B - Back",      "? - Help",        "Esc - Cancel/exit");
    putchar('\n');
    puts("Attributes:");
    menu_row("* = Tagged", "R = Read-only", "S = System", "H = Hidden");
    putchar('\n');
}

/* Each entry is one tag column, a full 8.3 name, and the attribute field.
 * For a two-digit user area, omit the space before the last prompt so the
 * cursor still fits on the 80-column line without wrapping. */
int display_prompt(const Browser *b, int files_on_line)
{
    const Entry *e;
    if (b->current < 0) {
        printf("%c%d: (%s) >", 'A' + b->area.drive, b->area.user,
               b->count ? "system/hidden only" : "no match");
        return 0;
    }
    if (files_on_line == 4) {
        putchar('\n');
        files_on_line = 0;
    }
    if (!files_on_line)
        printf("%c%d:", 'A' + b->area.drive, b->area.user);
    e = &b->entries[b->current];
    printf("%c%-12s %c%c%c", e->tagged ? '*' : ' ', e->name,
           e->readonly ? 'R' : '-', e->system ? 'S' : '-', e->hidden ? 'H' : '-');
    if (files_on_line < 3 || b->area.user < 10)
        putchar(' ');
    putchar('>');
    return files_on_line + 1;
}
