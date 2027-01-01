#include <string.h>
#include <x86.h>
#include "board.h"
#include "gfx.h"
#include "tube.h"

#define HERCULES_LEFT 40
/* The IBM PC ROM holds the 8 x 8 shapes of characters 0 to 127. */
#define FONT_SEGMENT 0xf000
#define FONT_OFFSET 0xfa6e
#define GLYPH 8

static int hercules;

int board_open(int reduced)
{
    const struct tube *tube = tube_open(TUBE_320X200, reduced);

    if (!tube)
        return 0;
    hercules = tube->mode == MODE_HERCULES;
    return tube->colors;
}

void board_warm(void)
{
    gfx_palette(CGA_PALETTE_GRY);
}

void board_close(void)
{
    tube_close();
}

static int across(int x)
{
    return hercules ? HERCULES_LEFT + 2 * x : x;
}

static int down(int y)
{
    return hercules ? y + y / 2 : y;
}

void board_fill(int left, int top, int right, int bottom, int color)
{
    gfx_fill_rect(across(left), down(top), across(right + 1) - 1, down(bottom + 1) - 1, color);
}

void board_box(int left, int top, int right, int bottom, int color)
{
    int l = across(left), t = down(top), r = across(right), b = down(bottom);

    gfx_line(l, t, r, t, color);
    gfx_line(l, b, r, b, color);
    gfx_line(l, t, l, b, color);
    gfx_line(r, t, r, b, color);
}

void board_row(int left, int y, const unsigned char *pixels, int count)
{
    static unsigned char twice[2 * BOARD_WIDTH];
    int i, line;

    if (!hercules) {
        gfx_scanline(left, y, pixels, count);
        return;
    }
    for (i = 0; i < count; i++)
        twice[2 * i] = twice[2 * i + 1] = pixels[i];
    for (line = down(y); line < down(y + 1); line++)
        gfx_scanline(across(left), line, twice, 2 * count);
}

void board_text(int column, int row, char *text, int color, int ground)
{
    static unsigned char pixels[BOARD_WIDTH];
    int length = strlen(text), y, i, x, bits;

    if (column < 0)
        return;
    if (length > BOARD_COLUMNS - column)
        length = BOARD_COLUMNS - column;
    for (y = 0; y < GLYPH; y++) {
        for (i = 0; i < length; i++) {
            bits = peekb(FONT_OFFSET + GLYPH * (text[i] & 127) + y, FONT_SEGMENT);
            for (x = 0; x < GLYPH; x++)
                pixels[GLYPH * i + x] = bits & (0x80 >> x) ? color : ground;
        }
        board_row(GLYPH * column, GLYPH * row + y, pixels, GLYPH * length);
    }
}
