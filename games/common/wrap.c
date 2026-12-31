#include "gfx.h"
#include "wrap.h"

/* Which edges of the frame a pixel lies beyond. */
#define LEFT_OF 1
#define RIGHT_OF 2
#define ABOVE 4
#define BELOW 8

static int left, top, right, bottom;

void wrap_frame(int l, int t, int r, int b)
{
    left = l;
    top = t;
    right = r;
    bottom = b;
}

static int beyond(int x, int y)
{
    return (x < left ? LEFT_OF : x > right ? RIGHT_OF : 0)
        | (y < top ? ABOVE : y > bottom ? BELOW : 0);
}

/* The part of a line that lies in the frame. */
static void inside(int x0, int y0, int x1, int y1, int color)
{
    int a = beyond(x0, y0), b = beyond(x1, y1), edge, cut, x, y;

    while (a | b) {
        if (a & b)
            return;
        cut = a ? a : b;
        if (cut & (ABOVE | BELOW)) {
            edge = cut & ABOVE ? top : bottom;
            x = x0 + (int)((long)(x1 - x0) * (edge - y0) / (y1 - y0));
            y = edge;
        } else {
            edge = cut & LEFT_OF ? left : right;
            y = y0 + (int)((long)(y1 - y0) * (edge - x0) / (x1 - x0));
            x = edge;
        }
        if (cut == a) {
            x0 = x;
            y0 = y;
            a = beyond(x0, y0);
        } else {
            x1 = x;
            y1 = y;
            b = beyond(x1, y1);
        }
    }
    gfx_line(x0, y0, x1, y1, color);
}

void wrap_line(int x0, int y0, int x1, int y1, int color)
{
    int either = beyond(x0, y0) | beyond(x1, y1);
    int width = right - left + 1, height = bottom - top + 1, shift_x, shift_y;

    if (!either) {
        gfx_line(x0, y0, x1, y1, color);
        return;
    }
    for (shift_x = -width; shift_x <= width; shift_x += width) {
        if ((shift_x < 0 && !(either & RIGHT_OF)) || (shift_x > 0 && !(either & LEFT_OF)))
            continue;
        for (shift_y = -height; shift_y <= height; shift_y += height) {
            if ((shift_y < 0 && !(either & BELOW)) || (shift_y > 0 && !(either & ABOVE)))
                continue;
            inside(x0 + shift_x, y0 + shift_y, x1 + shift_x, y1 + shift_y, color);
        }
    }
}
