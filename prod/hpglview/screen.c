/* Only this module knows the console and adapter interfaces. */
#include <string.h>
#include "conio.h"
#include "gfx.h"
#include "screen.h"

#define SCREEN_WIDTH 720 /* The widest mode, Hercules. */

static int mono, cancelled;

int screen_open(int cga, int *width, int *height)
{
    int caps, mode;

    caps = cga ? 0 : gfx_color_caps();
    if (caps & GFX_CAP_VGA) mode = MODE_VGA_640X480;
    else if (caps & GFX_CAP_EGA_350) mode = MODE_EGA_640X350;
    else if (caps & GFX_CAP_EGA_200) mode = MODE_EGA_640X200;
    else mode = cga ? MODE_CGA_640X200 : MODE_HERCULES;

    /* Hercules is probed by the mode request itself. A rejected request
     * leaves the console intact, so it is safe to try CGA next. */
    if (gfx_mode(mode)) {
        if (mode != MODE_HERCULES) return 0;
        mode = MODE_CGA_640X200;
        if (gfx_mode(mode)) return 0;
    }
    mono = mode == MODE_HERCULES || mode == MODE_CGA_640X200;
    gfx_size(width, height);
    return 1;
}

/* Keep the hardware palette stable. Remapping a pen affects only
 * future strokes. Reserve black for the background on a dark screen. */
static int color(const ink_t *pen)
{
    static const unsigned char colors[] = {15, 12, 10, 14, 9, 13, 11, 7};
    static int red = -1, green, blue, best;
    int i, r, g, b, base, distance, minimum = 32767;

    if (mono) return 1;
    if (pen->red < 0) return colors[(pen->number - 1) & 7];
    if (red == pen->red && green == pen->green && blue == pen->blue)
        return best;
    red = pen->red;
    green = pen->green;
    blue = pen->blue;
    if (!red && !green && !blue) return best = 15;
    for (i = 1; i < 16; ++i) {
        base = i & 8 ? 85 : 0;
        r = (red - base - (i & 4 ? 170 : 0)) / 4;
        g = (green - base - (i == 6 ? 85 : (i & 2 ? 170 : 0))) / 4;
        b = (blue - base - (i & 1 ? 170 : 0)) / 4;
        distance = r * r + g * g + b * b;
        if (distance < minimum) {
            minimum = distance;
            best = i;
        }
    }
    return best;
}

void screen_line(int x0, int y0, int x1, int y1, const ink_t *pen)
{
    static unsigned char run[SCREEN_WIDTH];
    static int filled = -1;
    int ink = color(pen);

    if (y0 != y1) {
        gfx_line(x0, y0, x1, y1, ink);
        return;
    }
    /* Filled shapes arrive as horizontal runs, which the library copies
     * whole bytes at a time. */
    if (ink != filled) memset(run, filled = ink, sizeof(run));
    gfx_scanline(x0 < x1 ? x0 : x1, y0, run, (x0 < x1 ? x1 - x0 : x0 - x1) + 1);
}

int screen_cancel(void)
{
    int key;

    /* Only one preview per invocation. A nested span or dash loop may
     * consume the key before the reader next polls the console. */
    if (cancelled) return 1;
    if (!kbhit()) return 0;
    key = getch();
    cancelled = key == 27 || key == 3 || key == 'q' || key == 'Q';
    return cancelled;
}

void screen_wait(void)
{
    if (!cancelled) getch();
}

void screen_close(void)
{
    gfx_mode(MODE_TEXT);
}
