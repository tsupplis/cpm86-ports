/* IBM PC text console for the DOS 1 build. All BIOS writes use the active
 * display page; function 09h writes attributes without wrapping or scrolling. */
#include <regs.h>
#include <string.h>
#include "edkeys.h"

enum { ROWS = 25, MAX_COLS = 80 };
static int page, cols;
static unsigned painted[ROWS][MAX_COLS];
static union REGS regs;

void screenInvalidate(void)
{
    /* Zero cannot match a painted cell: normal and reverse attributes are nonzero. */
    memset(painted, 0, sizeof(painted));
}

int screenOpen(int *height, int *width)
{
    int mode;
    regs.h.ah = 0x0f;
    int86(0x10, &regs, &regs);
    mode = regs.h.al & 0x7f;
    if (mode > 3 && mode != 7)
        return 0;
    page = regs.h.bh;
    cols = regs.h.ah;
    if (cols != 40 && cols != 80)
        return 0;
    *width = cols;
    *height = ROWS - 2;
    screenInvalidate();
    return 1;
}

void screenCursor(int row, int col)
{
    regs.h.ah = 2;
    regs.h.bh = page;
    regs.h.dh = row;
    regs.h.dl = col;
    int86(0x10, &regs, &regs);
}

static unsigned cell(int x, const char *text, int length, int attr, int first, int last)
{
    unsigned char ch = x < length ? text[x] : ' ';
    if (ch < 32 || ch >= 127) {
        ch = '?';
        attr = 0x70;
    }
    if (x >= first && x < last)
        attr = 0x70;
    return ((unsigned)attr << 8) | ch;
}

void screenLine(int row, const char *text, int length, int attr, int first, int last)
{
    int x = 0, start;
    unsigned value;

    while (x < cols) {
        value = cell(x, text, length, attr, first, last);
        if (painted[row][x] == value) {
            ++x;
            continue;
        }
        start = x;
        do {
            painted[row][x++] = value;
        } while (x < cols && cell(x, text, length, attr, first, last) == value);
        screenCursor(row, start);
        regs.h.ah = 9;
        regs.h.al = (unsigned char)value;
        regs.h.bh = page;
        regs.h.bl = value >> 8;
        regs.x.cx = x - start;
        int86(0x10, &regs, &regs);
    }
}

void screenClose(void)
{
    /* Diagnostics can write outside our cache. Clear the active page and
     * return the cursor to the top without changing the display mode. */
    int row;
    screenInvalidate();
    for (row = 0; row < ROWS; ++row)
        screenLine(row, "", 0, 7, 0, 0);
    screenCursor(0, 0);
}

int screenReadKey(void)
{
    regs.x.ax = 0;
    int86(0x16, &regs, &regs);
    return regs.h.al ? regs.h.al : editorScanKey(regs.h.ah);
}
