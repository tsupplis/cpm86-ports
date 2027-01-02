/* The text display: 80 x 24, two characters for a cell. The status and the
 * message are in the middle. */
#include "conio.h"
#include "slscreen.h"

#define TEXT_LEFT 20
#define GAUGE_CHARS (2 * SQUARE_CELLS * COLS)
#define PLACES (SQUARE_CELLS * SQUARE_CELLS)
#define MIDDLE (PLACES / 2)

/* IBM PC colors. */
enum { BLUE = 11, BROWN = 6, GREY = 8, LIGHT = 7, RED = 12, WHITE = 15, YELLOW = 14 };

/* The cells of a square, row by row: a pipe (p), the body of a tank (t), a
 * boulder (b), the valve of a source (s), the drain (d), its rim (r), or ground. */
static char *plans[KINDS] = {
    "    .    ", "   ppp   ", " p  p  p ", " p ppp p ",
    "    pp p ", "   pp  p ", " p  pp   ", " p pp    ",
    "tttptpttt", "tptttttpt",
    " p  s    ", "    sp   ", "    s  p ", "   ps    ",
    "bbbbbbbbb", "rrrrdrrrr"
};
static char tones[] = {LIGHT, WHITE, YELLOW};
static int mono, ink;
static int gauge_end;           /* characters of its full part */

static void set_ink(int color)
{
    if (!mono && color != ink)
        textcolor(0x40 | color);    /* printable VT52 palette byte */
    ink = color;
}

static void put(char *text, int color)
{
    set_ink(color);
    cputs(text);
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

/* Whether the water has reached a place of a square. Places 1, 3, 5 and 7 are
 * at its sides. The water fills three places in a row, each in a third of the
 * stages. */
static int is_wet(int kind, const struct stream *stream, int place)
{
    static signed char sides[PLACES] = {-1, UP, -1, LEFT, -1, RIGHT, -1, DOWN, -1};
    const struct stream *s;

    if (!stream)
        return 0;
    if (sides[place] < 0)
        return stream[0].stage >= 2 * STAGES / 3 || stream[1].stage >= 2 * STAGES / 3;
    s = &stream[STREAM(kind, sides[place])];
    return s->stage >= (s->from == sides[place] ? STAGES / 3 : STAGES);
}

static void draw_cell(int kind, const struct stream *stream, int place)
{
    switch (plans[kind][place]) {
    case 'p':
    case 't':
        if (is_wet(kind, stream, place))
            put("\333\333", BLUE);
        else if (plans[kind][place] == 'p')
            put("\260\260", LIGHT);
        else
            put("\261\261", GREY);
        break;
    case 'b': put("\262\262", BROWN); break;
    case 's': put("()", RED); break;
    case 'd': put("\\/", WHITE); break;
    case 'r': put("::", WHITE); break;
    case '.': put(" .", BROWN); break;
    default: cputs("  ");
    }
}

static void draw_kind(int col, int row, int kind, const struct stream *stream)
{
    int place;

    for (place = 0; place < PLACES; ++place) {
        if (place % SQUARE_CELLS == 0)
            gotoxy(row + place / SQUARE_CELLS, 2 * col);
        draw_cell(kind, stream, place);
    }
}

static void draw_square(const struct game *g, int at, enum mark mark)
{
    int col = BOARD_COL + SQUARE_CELLS * (at % COLS);
    int row = BOARD_ROW + SQUARE_CELLS * (at / COLS), i;

    draw_kind(col, row, g->kind[at], g->stream[at]);
    if (mark == PLAIN)
        return;
    for (i = 0; i < SQUARE_CELLS; i += SQUARE_CELLS - 1) {
        gotoxy(row + i, 2 * col);
        put("[", mark == BUSY ? RED : YELLOW);
        gotoxy(row + i, 2 * (col + SQUARE_CELLS) - 1);
        put("]", mark == BUSY ? RED : YELLOW);
    }
}

static void draw_water(const struct game *g, int at, enum mark mark)
{
    const struct stream *s = &g->stream[at][STREAM(g->kind[at], g->side)];

    if (s->stage % (STAGES / 3) == 0)
        draw_square(g, at, mark);
}

static void draw_queue(const struct game *g)
{
    int i;

    for (i = 0; i < QUEUE; ++i)
        draw_kind(QUEUE_COL, QUEUE_ROW(i), g->queue[i], (const struct stream *)0);
}

static void draw_gauge(const struct game *g)
{
    int end = (int)((long)GAUGE_CHARS * g->wait / g->delay);

    while (gauge_end > end) {
        gotoxy(GAUGE_ROW, 2 * BOARD_COL + --gauge_end);
        cputs(" ");
    }
}

static void draw_level(const struct game *g)
{
    int at;

    for (at = 0; at < SQUARES; ++at)
        draw_square(g, at, PLAIN);
    gotoxy(LABEL_ROW, 2 * QUEUE_COL + 1);
    put("Next", LIGHT);
    gotoxy(NEXT_ROW + 1, 2 * QUEUE_COL - 3);
    put(">>", YELLOW);
    draw_queue(g);
    gotoxy(GAUGE_ROW, 2 * BOARD_COL);
    for (gauge_end = 0; gauge_end < GAUGE_CHARS; ++gauge_end)
        put("=", BLUE);
    draw_gauge(g);
}

static void draw_text(int col, int row, char *text, enum tone tone)
{
    gotoxy(row, TEXT_LEFT + col);
    put(text, tones[tone]);
}

static void close_text(void)
{
    set_ink(LIGHT);
    wrapline(WRAPLINE_ON);
    clrscr();
    cursor(CURSOR_ON);
}

const struct display text_display = {
    open_text, draw_level, draw_square, draw_water, draw_queue, draw_gauge,
    draw_text, close_text
};
