/* The graphics display: 320 x 200, one 8 x 8 tile per cell. */
#include <string.h>
#include "conio.h"
#include "gfx.h"
#include "rkart.h"
#include "rkscreen.h"
#include "host.h"

static gfx_tile_t tiles[KINDS][FRAMES];
static unsigned char inks[3];       /* by tone */

/* Neighbors use different frames, so whatever moves is animated. */
#define TILE(g, at, x, y) \
    (&tiles[KIND((g)->cell[at])][((x) + (y)) & 1])

/* Returns the BIOS mode in use, or zero. */
static int set_mode(int cga)
{
    int caps = cga ? 0 : gfx_color_caps();

    if ((caps & GFX_CAP_VGA) && gfx_mode(MODE_VGA_320X200) == 0)
        return MODE_VGA_320X200;
    if ((caps & GFX_CAP_EGA_200) && gfx_mode(MODE_EGA_320X200) == 0)
        return MODE_EGA_320X200;
    if (host_color() && gfx_mode(MODE_CGA_320X200) == 0) {
        gfx_palette(0x10);          /* black background, bright inks */
        gfx_palette(CGA_PALETTE_CMW);
        return MODE_CGA_320X200;
    }
    return 0;
}

static int open_graphics(int cga)
{
    int mode = set_mode(cga);

    if (!mode)
        return 0;
    cga = mode == MODE_CGA_320X200;
    inks[DIM] = cga ? 1 : 7;
    inks[BRIGHT] = cga ? 3 : 15;
    inks[ACCENT] = cga ? 2 : 14;
    art_build(tiles, cga);
    return 1;
}

/* Draw count cells of one cave row, from cell number at. A whole pixel row
 * at once is much faster than one tile after the other. */
static void draw_run(const struct game *g, int at, int count)
{
    static unsigned char line[8 * COLS];
    static const gfx_tile_t *tile[COLS];
    int x = at % COLS, y = at / COLS, i, row;

    for (i = 0; i < count; ++i)
        tile[i] = TILE(g, at + i, x + i, y);
    for (row = 0; row < 8; ++row) {
        for (i = 0; i < count; ++i)
            memcpy(line + 8 * i, tile[i]->pixels[row], 8);
        gfx_scanline(8 * x, 8 * (CAVE_ROW + y) + row, line, 8 * count);
    }
}

static void draw_cave(const struct game *g)
{
    int y;

    for (y = 0; y < ROWS; ++y)
        draw_run(g, y * COLS, COLS);
}

/* Changed cells that follow each other in a row are drawn together. */
static void draw_changes(const struct game *g)
{
    int i = 0, first, count;

    while (i < g->changes) {
        first = g->changed[i];
        count = 1;
        while (++i < g->changes && g->changed[i] == first + count &&
               (first + count) % COLS)
            ++count;
        draw_run(g, first, count);
    }
}

static void draw_text(int col, int row, char *text, enum tone tone)
{
    gfx_text(col, row, text, inks[tone]);
}

static void close_graphics(void)
{
    gfx_mode(MODE_TEXT);
    clrscr();       /* the console must learn that the screen is empty */
}

const struct display graphics_display = {
    open_graphics, draw_cave, draw_changes, draw_text, close_graphics
};
