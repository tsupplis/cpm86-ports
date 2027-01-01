#include "swscreen.h"
#include "swsky.h"
#include "swstars.h"

#define WINDOW SKY_WINDOW
#define SCREEN_UNITS (65536L / WINDOW)   /* of screen_x and screen_y to a sky unit */
#define FRAMES_PER_UNIT 32      /* the sky moves one unit to the right */
#define MENDED 8                /* stars looked at each frame */
#define NOWHERE (-32767 - 1)

static int offset;              /* the sky unit at the right edge */
static int column[SKY_STARS];   /* where each star is drawn, or NOWHERE */
static int frames, next;

static int place(const struct sky_star *s)
{
    int d = s->along - offset;

    d += d < 0 ? WINDOW : WINDOW - SKY_AROUND;
    return d > 0 && d < WINDOW ? screen_x((d - WINDOW / 2) * (int)SCREEN_UNITS) : NOWHERE;
}

static enum ink brightness(int star)
{
    int class = 0;

    while (star >= sky_ends[class])
        class++;
    return (enum ink)(SKY_INK + class);
}

/* Draws the star again, at its new place if the sky moved. */
static void mend(int star)
{
    int x = place(&sky[star]), y = screen_y(sky[star].up * (int)SCREEN_UNITS);

    if (column[star] != x && column[star] != NOWHERE)
        screen_line(column[star], y, column[star], y, BLACK);
    column[star] = x;
    if (x != NOWHERE)
        screen_line(x, y, x, y, brightness(star));
}

void stars_open(void)
{
    int star;

    offset = SKY_AROUND / 2;
    frames = next = 0;
    for (star = 0; star < SKY_STARS; star++) {
        column[star] = NOWHERE;
        mend(star);
    }
}

void stars_tick(void)
{
    int n;

    if (++frames == FRAMES_PER_UNIT) {
        frames = 0;
        offset = (offset + SKY_AROUND - 1) % SKY_AROUND;
    }
    for (n = 0; n < MENDED; n++) {
        mend(next);
        next = (next + 1) % SKY_STARS;
    }
}
