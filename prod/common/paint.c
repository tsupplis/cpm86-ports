/* Each character costs a BDOS call, about 1.3 ms at 4.77 MHz. */
#include <string.h>
#include "colors.h"
#include "conio.h"
#include "paint.h"

static const char *colors[] = {
    COLOR_NORMAL, COLOR_TITLE, COLOR_SELECTED, COLOR_ACCENT
};

static char previous[INPUT_ROW][LINE_WIDTH + 1];
static char styles[INPUT_ROW];

void paint_clear(void)
{
    cputs((char *)colors[NORMAL]);
    clrscr();
    memset(previous, 0, sizeof(previous));
    memset(styles, NORMAL, sizeof(styles));
}

void paint_line(int row, const char *text, int style)
{
    int same = 0;
    if (row < INPUT_ROW) {
        if (styles[row] == style) {
            if (!strcmp(previous[row], text))
                return;
            while (text[same] && text[same] == previous[row][same])
                ++same;
        }
        styles[row] = style;
        strcpy(previous[row] + same, text + same);
    }
    gotoxy(row, same);
    cputs((char *)colors[style]);
    clreol();
    cputs((char *)text + same);
    cputs((char *)colors[NORMAL]);
}

void paint_cells(int row, int column, int count, int style)
{
    char text[LINE_WIDTH + 1];
    memcpy(text, previous[row] + column, count);
    text[count] = 0;
    gotoxy(row, column);
    cputs((char *)colors[style]);
    cputs(text);
    cputs((char *)colors[NORMAL]);
}

/* Delete before inserting: both commands move everything down to the last
 * line, and this order leaves the rows below the block in place. */
void paint_scroll(int top, int last, int up)
{
    int from = up ? top + 1 : top, to = up ? top : top + 1;
    int blank = up ? last : top;
    gotoxy(up ? top : last, 0);
    delline();
    gotoxy(blank, 0);
    insline();
    memmove(previous[to], previous[from], (last - top) * sizeof(previous[0]));
    memmove(styles + to, styles + from, last - top);
    previous[blank][0] = 0;
    styles[blank] = NORMAL;
}
