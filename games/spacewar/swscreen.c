#include "conio.h"
#include "gfx.h"
#include "host.h"
#include "swscreen.h"

#define LABEL 3             /* characters */

struct tube {
    int mode;
    int width, height;      /* pixels */
    int across, down;       /* pixels to 4096 quarter units: the square is 16 times that */
    int columns;            /* of text */
    int colors;
};

static const struct tube tubes[] = {
    { MODE_VGA_320X200, 320, 200, 15, 12, 40, 16 },
    { MODE_EGA_320X200, 320, 200, 15, 12, 40, 16 },
    { MODE_CGA_320X200, 320, 200, 15, 12, 40, 4 },
    { MODE_HERCULES, 720, 348, 34, 22, 90, 2 }
};
/* By ink: black, needle, wedge, torpedo, star, blast and four of sky. */
static const unsigned char sixteen[] = { 0, 11, 10, 12, 14, 15, 15, 7, 8, 8 };
static const unsigned char four[] = { 0, 1, 2, 3, 3, 3, 3, 3, 1, 1 };

static const struct tube *tube;
static int left, bottom;

static int available(const struct tube *t)
{
    int caps = gfx_color_caps();

    switch (t->mode) {
    case MODE_VGA_320X200: return caps & GFX_CAP_VGA;
    case MODE_EGA_320X200: return caps & GFX_CAP_EGA_200;
    case MODE_CGA_320X200: return host_color();
    }
    return !host_color();
}

int screen_open(int reduced)
{
    const struct tube *t;

    for (t = tubes; t < tubes + sizeof tubes / sizeof *tubes; t++)
        if (!(reduced && t->colors == 16) && available(t) && gfx_mode(t->mode) == 0) {
            tube = t;
            if (t->colors == 4) {
                gfx_palette(0x10);              /* black background, bright inks */
                gfx_palette(CGA_PALETTE_CMW);
            }
            left = (t->width - 16 * t->across) / 2;
            bottom = (t->height + 16 * t->down) / 2 - 1;
            return 1;
        }
    return 0;
}

void screen_close(void)
{
    gfx_mode(MODE_TEXT);
    clrscr();
}

int screen_across(void)
{
    return tube->across;
}

int screen_down(void)
{
    return tube->down;
}

int screen_x(int x)
{
    return left + (int)((((unsigned)x + 0x8000u) >> 6) * tube->across >> 6);
}

int screen_y(int y)
{
    return bottom - (int)((((unsigned)y + 0x8000u) >> 6) * tube->down >> 6);
}

static int color(enum ink ink)
{
    switch (tube->colors) {
    case 16: return sixteen[ink];
    case 4: return four[ink];
    }
    return ink != BLACK;
}

void screen_line(int x0, int y0, int x1, int y1, enum ink ink)
{
    gfx_line(x0, y0, x1, y1, color(ink));
}

void screen_label(int right, char *text, enum ink ink)
{
    gfx_text(right ? tube->columns - LABEL : 0, 0, text, color(ink));
}
