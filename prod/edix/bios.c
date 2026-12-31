/* IBM PC text console for the DOS 1 build. All BIOS writes use the active
 * display page; function 09h writes attributes without wrapping or scrolling. */
#include <regs.h>
#include <string.h>
#include "edkeys.h"

enum { ROWS = 25, MAX_COLS = 80 };
static int page, cols;
static unsigned cursor_shape; /* scan lines at Open: start in the high byte */
static int cursor_hidden;
#define NO_CURSOR 0x2000
typedef struct {
    char text[MAX_COLS];
    int length, attr, first, last;
} painted_row;
static painted_row painted[ROWS];
static union REGS regs;

/* dosguard.asm: keep Ctrl-C and disk errors from ending the session. */
void guard(void);
void unguard(void);

void screenInvalidate(void)
{
    /* Zero cannot match a painted row: normal and reverse attributes are nonzero. */
    memset(painted, 0, sizeof(painted));
}

/* INT 10h/01h takes the start and end scan lines in CH and CL. */
static void setShape(unsigned shape)
{
    regs.h.ah = 1;
    regs.x.cx = shape;
    int86(0x10, &regs, &regs);
    cursor_hidden = shape == NO_CURSOR;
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
    /* INT 10h/03h returns the cursor shape in CX. The monochrome adapter's
     * BIOS reports the colour shape 0607h, which would sit mid-character. */
    regs.h.ah = 3;
    regs.h.bh = page;
    int86(0x10, &regs, &regs);
    cursor_shape = regs.x.cx;
    if (mode == 7 && cursor_shape == 0x0607)
        cursor_shape = 0x0b0c;
    *width = cols;
    *height = ROWS - 2;
    screenInvalidate();
    guard();
    return 1;
}

static void moveCursor(int row, int col)
{
    regs.h.ah = 2;
    regs.h.bh = page;
    regs.h.dh = row;
    regs.h.dl = col;
    int86(0x10, &regs, &regs);
}

/* BIOS text output needs the hardware cursor at every cell it writes. Hide
 * the cursor while a frame is painted, or it visibly runs across the screen.
 * Only screenCursor, which ends the frame, shows it again. */
void screenCursor(int row, int col)
{
    moveCursor(row, col);
    if (cursor_hidden)
        setShape(cursor_shape);
}

/* Low byte is the character, high byte its video attribute. */
static unsigned cell(const painted_row *line, int x)
{
    unsigned char ch = x < line->length ? line->text[x] : ' ';
    int attr = line->attr;
    if (ch < 32 || ch >= 127) {
        ch = '?';
        attr = 0x70;
    }
    if (x >= line->first && x < line->last)
        attr = 0x70;
    return ((unsigned)attr << 8) | ch;
}

/* Most rows are unchanged after a keystroke, so reject them with one
 * comparison before comparing cells. */
void screenLine(int row, const char *text, int length, int attr, int first, int last)
{
    painted_row *old = &painted[row];
    static painted_row line;
    int x = 0, start;
    unsigned value;

    if (length > cols)
        length = cols;
    if (old->length == length && old->attr == attr && old->first == first &&
        old->last == last && !memcmp(old->text, text, length))
        return;
    memcpy(line.text, text, length);
    line.length = length;
    line.attr = attr;
    line.first = first;
    line.last = last;
    while (x < cols) {
        value = cell(&line, x);
        if (value == cell(old, x)) {
            ++x;
            continue;
        }
        start = x++;
        while (x < cols && cell(&line, x) == value)
            ++x;
        if (!cursor_hidden)
            setShape(NO_CURSOR);
        moveCursor(row, start);
        regs.h.ah = 9;
        regs.h.al = (unsigned char)value;
        regs.h.bh = page;
        regs.h.bl = value >> 8;
        regs.x.cx = x - start;
        int86(0x10, &regs, &regs);
    }
    *old = line;
}

/* INT 10h/06h scrolls a window up and 07h down. One call moves the text far
 * faster than writing every cell. Keep the record of painted rows in step. */
void screenScroll(int first, int last, int count)
{
    painted_row *from = &painted[first];
    int size = count < 0 ? -count : count, kept = last - first + 1 - size;
    regs.x.ax = (count < 0 ? 0x0700 : 0x0600) + size;
    regs.h.bh = 7;
    regs.x.cx = first << 8;
    regs.x.dx = (last << 8) + cols - 1;
    int86(0x10, &regs, &regs);
    if (count > 0) {
        memmove(from, from + size, kept * sizeof(*from));
        from += kept;
    } else
        memmove(from + size, from, kept * sizeof(*from));
    memset(from, 0, size * sizeof(*from));
    while (size--)
        from++->attr = 7;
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
    unguard();
}

/* INT 16h/01h sets the zero flag (bit 6) while no key is ready. */
int screenKeyWaiting(void)
{
    regs.x.ax = 0x0100;
    return !(int86(0x16, &regs, &regs) & 0x40);
}

int screenReadKey(void)
{
    regs.x.ax = 0;
    int86(0x16, &regs, &regs);
    return regs.h.al ? regs.h.al : editorScanKey(regs.h.ah);
}
