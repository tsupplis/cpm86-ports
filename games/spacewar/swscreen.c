#include "gfx.h"
#include "swscreen.h"
#include "tube.h"
#include "wrap.h"

#define LABEL 3             /* characters */

/* By ink: black, needle, wedge, torpedo, star, blast and four of sky. */
static const unsigned char sixteen[] = { 0, 11, 10, 12, 14, 15, 15, 7, 8, 8 };
static const unsigned char four[] = { 0, 1, 2, 3, 3, 3, 3, 3, 1, 1 };

static const struct tube *tube;
static int across, down;    /* pixels to 4096 quarter units: the square is 16 times that */
static int left, bottom;

int screen_open(int coarse, int reduced)
{
    tube = tube_open(coarse >= 2 ? TUBE_320X200 : coarse ? TUBE_640X200 : TUBE_640X350,
        reduced);
    if (!tube)
        return 0;
    across = tube->width == 720 ? 34 : tube->width == 640 ? 30 : 15;
    /* 352 lines on 350 or 348: wrap_line draws through gfx_line, which
     * leaves out the one or two lines past each edge. */
    down = tube->height > 200 ? 22 : 12;
    left = (tube->width - 16 * across) / 2;
    bottom = (tube->height + 16 * down) / 2 - 1;
    wrap_frame(left, bottom - 16 * down + 1, left + 16 * across - 1, bottom);
    return 1;
}

void screen_close(void)
{
    tube_close();
}

int screen_across(void)
{
    return across;
}

int screen_down(void)
{
    return down;
}

int screen_x(int x)
{
    return left + (int)((((unsigned)x + 0x8000u) >> 6) * across >> 6);
}

int screen_y(int y)
{
    return bottom - (int)((((unsigned)y + 0x8000u) >> 6) * down >> 6);
}

static int color(enum ink ink)
{
    return tube_color(tube, sixteen, four, ink);
}

void screen_line(int x0, int y0, int x1, int y1, enum ink ink)
{
    wrap_line(x0, y0, x1, y1, color(ink));
}

void screen_label(int right, char *text, enum ink ink)
{
    gfx_text(right ? tube->columns - LABEL : 0, 0, text, color(ink));
}
