/* The graphics display: 320 x 200, a picture of 24 x 24 pixels for a square. */
#include "gfx.h"
#include "host.h"
#include "slart.h"
#include "slscreen.h"
#include "tube.h"

#define CELL 8                  /* pixels */
#define BOARD_LEFT (CELL * BOARD_COL)
#define BOARD_TOP (CELL * BOARD_ROW)
#define BOARD_WIDTH (SIDE * COLS)
#define BOARD_HEIGHT (SIDE * ROWS)
#define GAUGE_TOP (CELL * GAUGE_ROW + 2)
#define GAUGE_HEIGHT 4
#define CORNER 8                /* pixels of the cursor from each corner */
#define THICK 2

enum ink { EDGE, GAUGE_FULL, GAUGE_EMPTY, WARNING, INKS };

static const unsigned char sixteen[INKS] = {8, 11, 8, 12}, four[INKS] = {1, 1, 0, 2};
static const unsigned char sixteen_tones[] = {7, 15, 14}, four_tones[] = {1, 3, 2};
static const unsigned char *inks, *tones;
static int gauge_end;           /* the right end of its full part */

/* Without a color adapter there is no mode of 320 x 200 pixels. */
static int open_graphics(int reduced)
{
    const struct tube *tube = host_color() ? tube_open(TUBE_320X200, reduced) : 0;
    int cga;

    if (!tube)
        return 0;
    cga = tube->colors == 4;
    inks = cga ? four : sixteen;
    tones = cga ? four_tones : sixteen_tones;
    art_build(cga);
    return 1;
}

static void mark_row(unsigned char *pixels, int y, int color)
{
    int i, width;

    if (y >= CORNER && y < SIDE - CORNER)
        return;
    width = y < THICK || y >= SIDE - THICK ? CORNER : THICK;
    for (i = 0; i < width; ++i)
        pixels[i] = pixels[SIDE - 1 - i] = color;
}

static void draw_square(const struct game *g, int at, enum mark mark)
{
    static unsigned char line[SIDE];
    int left = BOARD_LEFT + SIDE * (at % COLS), top = BOARD_TOP + SIDE * (at / COLS), y;

    for (y = 0; y < SIDE; ++y) {
        art_row(line, g->kind[at], g->stream[at], y);
        if (mark != PLAIN)
            mark_row(line, y, mark == BUSY ? inks[WARNING] : tones[ACCENT]);
        gfx_scanline(left, top + y, line, SIDE);
    }
}

static void draw_queue(const struct game *g)
{
    static unsigned char line[SIDE];
    int i, y;

    for (i = 0; i < QUEUE; ++i)
        for (y = 0; y < SIDE; ++y) {
            art_row(line, g->queue[i], (const struct stream *)0, y);
            gfx_scanline(CELL * QUEUE_COL, CELL * QUEUE_ROW(i) + y, line, SIDE);
        }
}

static void draw_gauge(const struct game *g)
{
    int end = BOARD_LEFT + (int)((long)BOARD_WIDTH * g->wait / g->delay);

    if (end < gauge_end)
        gfx_fill_rect(end, GAUGE_TOP, gauge_end - 1, GAUGE_TOP + GAUGE_HEIGHT - 1,
                      inks[GAUGE_EMPTY]);
    gauge_end = end;
}

static void draw_frame(void)
{
    int left = CELL * QUEUE_COL, top = CELL * NEXT_ROW, i;

    for (i = 1; i <= THICK; ++i)
        gfx_rect(left - i, top - i, left + SIDE - 1 + i, top + SIDE - 1 + i, tones[ACCENT]);
    gfx_line(BOARD_LEFT - 2, BOARD_TOP, BOARD_LEFT - 2, BOARD_TOP + BOARD_HEIGHT - 1, inks[EDGE]);
    gfx_line(BOARD_LEFT + BOARD_WIDTH + 1, BOARD_TOP,
             BOARD_LEFT + BOARD_WIDTH + 1, BOARD_TOP + BOARD_HEIGHT - 1, inks[EDGE]);
}

static void draw_text(int col, int row, char *text, enum tone tone)
{
    gfx_text(col, row, text, tones[tone]);
}

/* A whole pixel row of the board at once is much faster than its squares. */
static void draw_level(const struct game *g)
{
    static unsigned char line[BOARD_WIDTH];
    unsigned char *pixels;
    int first, at, y, top = BOARD_TOP;

    for (first = 0; first < SQUARES; first += COLS, top += SIDE)
        for (y = 0; y < SIDE; ++y) {
            pixels = line;
            for (at = first; at < first + COLS; ++at, pixels += SIDE)
                art_row(pixels, g->kind[at], g->stream[at], y);
            gfx_scanline(BOARD_LEFT, top + y, line, BOARD_WIDTH);
        }
    draw_frame();
    draw_text(QUEUE_COL, LABEL_ROW, "Next", DIM);
    draw_queue(g);
    gauge_end = BOARD_LEFT + BOARD_WIDTH;
    gfx_fill_rect(BOARD_LEFT, GAUGE_TOP, gauge_end - 1, GAUGE_TOP + GAUGE_HEIGHT - 1,
                  inks[GAUGE_FULL]);
    draw_gauge(g);
}

const struct display graphics_display = {
    open_graphics, draw_level, draw_square, draw_square, draw_queue, draw_gauge,
    draw_text, tube_close
};
