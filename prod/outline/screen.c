/* VT52 painting. Keep the hardware cursor hidden while rewriting cells.
 * The application supplies the document and owns the selected index. */
#include <stdio.h>
#include <string.h>
#include "conio.h"
#include "keys.h"
#include "screen.h"

#define NORMAL   "\033bG\033c@"
#define TITLE    "\033b@\033cB"
#define SELECTED "\033b@\033cG"
#define WIDTH 79

/* Cache rendered text rather than document indices. Edits can move a
 * whole branch while leaving most of the visible screen unchanged. */
static char previous[PAGE_ROWS][WIDTH + 1];
static int highlight, first;

static void reset_screen(void)
{
    cputs(NORMAL);
    clrscr();
    memset(previous, 0, sizeof(previous));
    highlight = -1;
    first = 0;
}

void screen_open(void)
{
    keys_open();
    reset_screen();
}

void screen_close(void)
{
    cputs(NORMAL);
    clrscr();
    keys_close();
}

static void line(int row, const char *text, const char *style)
{
    gotoxy(row, 0);
    cputs((char *)style);
    clreol();
    cputs((char *)text);
    cputs(NORMAL);
}

static void item_text(char *out, const Tree *tree, int index)
{
    const Item *item = &tree->items[index];
    int indent = 2 * item->depth;
    int width = WIDTH - indent - 2;
    char marker = '-';
    if (item->kind != NOTE) {
        if (index + 1 == tree->count || tree->items[index + 1].depth <= item->depth)
            marker = '.';
        else
            marker = item->kind == FOLDED ? '+' : '-';
    }
    memset(out, ' ', indent);
    out[indent] = item->kind == NOTE ? '|' : marker;
    out[indent + 1] = ' ';
    strncpy(out + indent + 2, item->text, width);
    out[WIDTH] = 0;
    if (strlen(item->text) > width)
        out[WIDTH - 1] = '>';
}

static int visible_items(const Tree *tree, int *rows)
{
    int i = 0, count = 0, selected = 0;
    while (i < tree->count) {
        if (i == tree->current)
            selected = count;
        rows[count++] = i;
        i = tree->items[i].kind == FOLDED ? branch_end(tree, i) : i + 1;
    }
    if (selected < first)
        first = selected;
    if (selected >= first + PAGE_ROWS)
        first = selected - PAGE_ROWS + 1;
    if (first + PAGE_ROWS > count)
        first = count > PAGE_ROWS ? count - PAGE_ROWS : 0;
    return count;
}

static void paint_items(const Tree *tree)
{
    int rows[MAX_ITEMS], count = visible_items(tree, rows);
    int row, index, selected = -1;
    char text[WIDTH + 1];
    for (row = 0; row < PAGE_ROWS; ++row) {
        text[0] = 0;
        if (first + row < count) {
            index = rows[first + row];
            item_text(text, tree, index);
            if (index == tree->current)
                selected = row;
        } else if (!count && !row)
            strcpy(text, "  Press H to create the first heading.");
        if (strcmp(previous[row], text) || (row == highlight) != (row == selected)) {
            line(row + 1, text, row == selected ? SELECTED : NORMAL);
            strcpy(previous[row], text);
        }
    }
    highlight = selected;
}

void screen_draw(const Tree *tree, const char *name, const char *message)
{
    char buffer[80];
    const Item *item;
    sprintf(buffer, " OUTLINE   %s%s    %d/%d    ? Help    S Save    Q Quit",
            *name ? name : "Untitled", tree->dirty ? " *" : "",
            tree->count ? tree->current + 1 : 0, tree->count);
    line(0, buffer, TITLE);
    paint_items(tree);
    if (tree->count) {
        item = &tree->items[tree->current];
        sprintf(buffer, "%d %s  %s", item->depth + 1, item->kind == NOTE ? "N" : "H", item->text);
        line(21, buffer, NORMAL);
    } else
        line(21, "", NORMAL);
    line(22, message ? message : "H Heading   A Child   N Note   Enter Edit   Space Fold   F Find   Z Undo",
         NORMAL);
    line(INPUT_ROW, "Ready", NORMAL);
}

void show_help(void)
{
    static const char *help[] = {
        " OUTLINE   |   Keyboard reference",
        "",
        " Up/K  Down/J     Previous / next visible item",
        " PgUp/PgDn        One screen       Home/End    First/last",
        " Left/Right       Close or go to parent / open or enter",
        " Space            Toggle branch         - / +       Close / open all",
        " F / G            Find text / next match, including hidden notes",
        "",
        " H                New sibling heading after this branch",
        " A / N            Append child heading / note",
        " Enter            Edit current text     Esc         Cancel input",
        " P / T or Tab     Promote / indent under the preceding heading",
        " U / D            Move up / down among siblings",
        " C / X            Duplicate / delete branch",
        " Z                Undo last change",
        "",
        " S / W            Save / save as a new .OTL file",
        " O                Open a saved .OTL file",
        " E                Export all to new .TXT file",
        " Q                Quit (asks before discarding changes)",
        "",
        " + closed branch    - open branch    . heading    | note    * unsaved",
        " Press any key to return"
    };
    int i;
    reset_screen();
    for (i = 0; i < sizeof(help) / sizeof(help[0]); ++i)
        line(i, help[i], !i ? TITLE : NORMAL);
    read_key();
    reset_screen();
}
