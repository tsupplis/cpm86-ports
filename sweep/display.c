/* The menu and browsing transcript use printable ASCII on an 80-column
 * console. No cursor addressing is required, including on virtual consoles. */
#include <stdio.h>
#include <string.h>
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
    puts("Attributes:");
    menu_row("* = Tagged", "R = Read-only", "S = System", "H = Hidden");
    putchar('\n');
}

/* Each entry begins with one separator. End the row before the next
 * entry would reach the terminal's wrap column, or after four files. */
void display_prompt(const Browser *b, PromptRow *row)
{
    char entry[28];
    int width;
    const Entry *e;
    if (b->current < 0) {
        printf("%c%d: (%s) >", 'A' + b->area.drive, b->area.user,
               b->count ? "system/hidden only" : "no match");
        return;
    }
    e = &b->entries[b->current];
    sprintf(entry, " %s%s %c%c%c >", e->tagged ? "*" : "", e->name,
            e->readonly ? 'R' : '-', e->system ? 'S' : '-', e->hidden ? 'H' : '-');
    width = strlen(entry);
    if (row->files && (row->files == 4 || row->width + width >= 80)) {
        putchar('\n');
        row->files = 0;
    }
    if (!row->files) {
        printf("%c%d:", 'A' + b->area.drive, b->area.user);
        row->width = b->area.user < 10 ? 3 : 4;
    }
    fputs(entry, stdout);
    row->width += width;
    ++row->files;
}
