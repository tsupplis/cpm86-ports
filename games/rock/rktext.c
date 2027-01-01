/* The text display: 80 x 24, two characters per cell. The status and the
 * message are in the middle. */
#include "conio.h"
#include "rkscreen.h"

struct look {
    char color;         /* IBM PC color */
    char *solid;        /* with color */
    char *plain;        /* distinct without color */
};

static struct look looks[KINDS] = {
    { 7, "  ", "  "},           /* SPACE */
    { 6, "\260\260", "\260\260"},
    {12, "\262\262", "\261\261"},
    { 9, "\333\333", "\333\333"},
    { 7, "[]", "[]"},           /* CLOSED */
    {14, "\360\360", "\360\360"},
    { 7, "()", "()"},           /* ROCK */
    {11, "<>", "<>"},
    {15, "@@", "@@"},           /* MINER */
    {12, "XX", "XX"},
    {13, "%%", "%%"},
    {10, "\261\261", "~~"},     /* SLIME */
    {14, "**", "**"},
    {14, "**", "**"}
};
static char tones[] = {7, 15, 14};

#define TEXT_LEFT 20

static int mono, ink;

static void set_ink(int color)
{
    if (!mono && color != ink)
        textcolor(0x40 | color);    /* printable VT52 palette byte */
    ink = color;
}

static int open_text(int reduced)
{
    mono = reduced;
    ink = -1;
    clrscr();
    cursor(CURSOR_OFF);
    wrapline(WRAPLINE_OFF);
    return 1;
}

static void draw_cell(int kind)
{
    set_ink(looks[kind].color);
    cputs(mono ? looks[kind].plain : looks[kind].solid);
}

static void draw_cave(const struct game *g)
{
    int x, y;

    for (y = 0; y < ROWS; ++y) {
        gotoxy(CAVE_ROW + y, 0);
        for (x = 0; x < COLS; ++x)
            draw_cell(KIND(g->cell[y * COLS + x]));
    }
}

static void draw_changes(const struct game *g)
{
    int i, at;

    for (i = 0; i < g->changes; ++i) {
        at = g->changed[i];
        gotoxy(CAVE_ROW + at / COLS, 2 * (at % COLS));
        draw_cell(KIND(g->cell[at]));
    }
}

static void draw_text(int col, int row, char *text, enum tone tone)
{
    set_ink(tones[tone]);
    gotoxy(row, TEXT_LEFT + col);
    cputs(text);
}

static void close_text(void)
{
    set_ink(7);
    wrapline(WRAPLINE_ON);
    clrscr();
    cursor(CURSOR_ON);
}

const struct display text_display = {
    open_text, draw_cave, draw_changes, draw_text, close_text
};
