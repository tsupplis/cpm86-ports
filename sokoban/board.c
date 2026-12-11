/* Screen layout and lifetime. The game supplies board coordinates;
 * the tile renderer works in pixels and owns the artwork. */
#include <stdio.h>
#include "gfx.h"
#include "util.h"
#include "board.h"
#include "sktiles.h"

extern int skvideo(int bios);

static int palette = CGA_PALETTE_GRY;
static int mode, left, top, fresh;
static int old_saved, old_moves, old_pushes;

int board_open(int cga)
{
    int version = osver();
    int bios = version == 0x22 || version >= 0x60 ||
               (version == 0x41 && !(ostype() & OSTYPE_MULTIUSER));
    int adapter = skvideo(bios);

    mode = MODE_VGA_320X200;
    if (cga || (bios && adapter != mode) || gfx_mode(mode) != 0) {
        mode = MODE_CGA_320X200;
        if (!adapter || gfx_mode(mode) != 0) return 0;
    }
    cga = mode == MODE_CGA_320X200;
    sktiles_init(cga);
    fresh = 1;
    return 1;
}

void board_close(void)
{
    gfx_mode(MODE_TEXT);
}

void board_frame(int rows, int cols, int level, int packets)
{
    char line[80];
    left = (320 - cols * 8) / 2;
    top = (192 - rows * 8) / 2;
    if (!fresh) gfx_mode(mode);
    fresh = 0;
    if (mode == MODE_CGA_320X200) {
        gfx_palette(0x10);  /* black background, high-intensity foreground */
        gfx_palette(palette);
    }
    sprintf(line, "L%d Boxes %d", level, packets);
    gfx_text(0, 24, line, 15);
    gfx_text(13, 24, "On", 15);
    gfx_text(20, 24, "M", 15);
    gfx_text(29, 24, "P", 15);
    /* BIOS teletype scrolls when the bottom-right cell is written. */
    gfx_text(38, 24, "?", 15);
    old_saved = old_moves = old_pushes = -1;
}

static void count_at(int column, int value, int *previous)
{
    char field[8];
    if (value != *previous) {
        sprintf(field, "%-5d", value);
        gfx_text(column, 24, field, 15);
        *previous = value;
    }
}

void board_palette(void)
{
    if (mode == MODE_CGA_320X200) {
        palette = palette == CGA_PALETTE_CMW ? CGA_PALETTE_GRY : CGA_PALETTE_CMW;
        gfx_palette(palette);
    }
}

void board_counts(int saved, int moves, int pushes)
{
    count_at(15, saved, &old_saved);
    count_at(21, moves, &old_moves);
    count_at(30, pushes, &old_pushes);
}

void board_cell(char symbol, int row, int col)
{
    sktiles_draw(symbol, left + 8 * col, top + 8 * row);
}
