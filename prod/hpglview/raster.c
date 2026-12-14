/* A convex polygon intersects a scanline in one interval. Trace its
 * edges with integer steps and send spans to the same display backend
 * as ordinary strokes. No frame buffer or floating point per pixel. */
#include "raster.h"
#include "screen.h"

static int left[480], right[480];

static void edge(int x, int y, int endx, int endy)
{
    int dx = endx - x, dy = endy - y;
    int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
    int error, twice;

    dx *= sx;
    dy *= sy;
    error = dx - dy;
    for (;;) {
        if (x < left[y]) left[y] = x;
        if (x > right[y]) right[y] = x;
        if (x == endx && y == endy) break;
        twice = 2 * error;
        if (twice > -dy) {
            error -= dy;
            x += sx;
        }
        if (twice < dx) {
            error += dx;
            y += sy;
        }
    }
}

void raster_draw(int *x, int *y, int n, const ink_t *ink)
{
    int i, j, top, bottom;

    if (n == 2) {
        screen_line(x[0], y[0], x[1], y[1], ink);
        return;
    }
    top = bottom = y[0];
    for (i = 1; i < n; ++i) {
        if (y[i] < top) top = y[i];
        if (y[i] > bottom) bottom = y[i];
    }
    for (i = top; i <= bottom; ++i) {
        left[i] = 720;
        right[i] = -1;
    }
    for (i = 0, j = n - 1; i < n; j = i++)
        edge(x[j], y[j], x[i], y[i]);
    for (i = top; i <= bottom; ++i) {
        if (!(i & 15) && screen_cancel()) return;
        if (left[i] <= right[i]) screen_line(left[i], i, right[i], i, ink);
    }
}
