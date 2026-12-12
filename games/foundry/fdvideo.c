/* Each casting has a raised rim, a shaded body and its own stamped mark.
 * Stamp silhouettes survive the reduction to four CGA colors. */
#include <stdio.h>
#include "gfx.h"
#include "util.h"
#include "fdvideo.h"

extern int fdadapt(int bios);

#define WELL_X 40
#define WELL_Y 40

static gfx_tile_t tiles[SHAPES + 1];
static int bright, steel, accent;

static void make_tiles(int cga)
{
    static unsigned char face[] = {4, 1, 6, 3, 5, 2, 8};
    static unsigned char light[] = {12, 9, 14, 11, 13, 10, 15};
    static unsigned char stamp[][4] = {
        {8, 8, 8, 14}, {0, 15, 0, 0}, {0, 15, 0, 15},
        {15, 9, 9, 15}, {1, 3, 6, 12}, {9, 9, 9, 15}, {14, 4, 4, 4}
    };
    int i, x, y, color;
    tiles[0].pixels[7][7] = cga ? 1 : 8;
    for (i = 0; i < SHAPES; ++i)
        for (y = 0; y < 8; ++y)
            for (x = 0; x < 8; ++x) {
                color = cga ? 1 + i % 2 : face[i];
                if (x == 7 || y == 7)
                    color = 0;
                else if (x == 0 || y == 0)
                    color = cga ? 3 : light[i];
                else if (x >= 2 && x <= 5 && y >= 2 && y <= 5 &&
                         (stamp[i][y - 2] & (8 >> (x - 2))))
                    color = cga ? 0 : light[i];
                tiles[i + 1].pixels[y][x] = color;
            }
}

void video_cell(int x, int y, int value)
{
    gfx_tile_draw(WELL_X + 8*x, WELL_Y + 8*y, &tiles[value], GFX_COPY);
}

int video_open(int cga)
{
    int x, y;
    int version = osver();
    int bios = version == 0x22 || version >= 0x60 ||
               (version == 0x41 && !(ostype() & OSTYPE_MULTIUSER));
    int adapter = fdadapt(bios);

    if (!cga)
        cga = (bios && adapter != MODE_VGA_320X200) ||
              gfx_mode(MODE_VGA_320X200) != 0;
    if (cga) {
        if (!adapter || gfx_mode(MODE_CGA_320X200) != 0)
            return 0;
        gfx_palette(0x10);
        gfx_palette(CGA_PALETTE_CMW);
    }
    bright = cga ? 3 : 15;
    steel = cga ? 1 : 8;
    accent = cga ? 2 : 14;
    make_tiles(cga);
    gfx_text(4, 2, "F O U N D R Y", accent);
    gfx_rect(WELL_X-4, WELL_Y-4, WELL_X+8*WIDTH+3, WELL_Y+8*HEIGHT+3, steel);
    gfx_rect(WELL_X-2, WELL_Y-2, WELL_X+8*WIDTH+1, WELL_Y+8*HEIGHT+1, bright);
    for (y = 0; y < HEIGHT; ++y)
        for (x = 0; x < WIDTH; ++x)
            video_cell(x, y, 0);
    gfx_text(17, 5, "INCOMING", bright);
    gfx_rect(135, 55, 176, 88, steel);
    gfx_text(17, 12, "Score", accent);
    gfx_text(17, 14, "Lines", accent);
    gfx_text(4, 21, "A/D slide   W rotate   S step", bright);
    gfx_text(4, 23, "Space drop  Q quit", bright);
    return 1;
}

void video_status(struct piece *next, unsigned long score, unsigned long lines)
{
    char field[12];
    int i, x, y;
    gfx_fill_rect(139, 59, 170, 82, 0);
    for (i = 0; i < cells(next->kind); ++i) {
        offset(next->kind, next->angle, i, &x, &y);
        gfx_tile_draw(139 + 8*x, 59 + 8*y, &tiles[next->kind + 1], GFX_COPY);
    }
    sprintf(field, "%10lu", score);
    gfx_text(23, 12, field, bright);
    sprintf(field, "%10lu", lines);
    gfx_text(23, 14, field, bright);
}

void video_close(void)
{
    gfx_mode(MODE_TEXT);
}
