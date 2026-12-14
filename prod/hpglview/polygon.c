/* Store a bounded compound path, then decompose it into trapezoids.
 * This handles concave shapes and holes without a screen-sized mask.
 * The same pieces drive measurement, hatching and solid rasterization. */
#include "polygon.h"

#define MAX_POINTS 768
#define START 2

typedef struct {
    double x, end;
    int winding;
} crossing_t;

static point_t points[MAX_POINTS];
static unsigned char flags[MAX_POINTS];
static crossing_t cuts[MAX_POINTS];
static int active, count, first, overflow;

void poly_reset(void)
{
    active = count = first = overflow = 0;
}

int poly_active(void)
{
    return active;
}

void poly_add(const map_t *m, double x, double y, int down)
{
    if (count == MAX_POINTS) {
        overflow = 1;
        return;
    }
    map_point(m, x, y, points + count);
    flags[count] = count == first ? START : down;
    ++count;
}

const char *poly_mode(int mode, const map_t *m, double x, double y, int down)
{
    if (!mode) {
        poly_reset();
        active = 1;
        poly_add(m, x, y, 0);
        return NULL;
    }
    if (!active) return "PM without polygon";
    if (count > first + 1 && (points[first].x != points[count-1].x ||
                              points[first].y != points[count-1].y)) {
        if (count == MAX_POINTS) overflow = 1;
        else {
            points[count] = points[first];
            flags[count++] = down;
        }
    }
    if (overflow) return "Polygon buffer full";
    first = count;
    active = mode == 1;
    return NULL;
}

/* Insert intersections in left-to-right order at the base of a band.
 * At a shared vertex order by outgoing slope. Horizontal edges have no
 * crossing, and the half-open interval counts a joint only once. */
static int crossings(double y, double top)
{
    point_t *a, *b;
    double slope, x, end;
    int i, j, n = 0;

    for (i = 1; i < count; ++i) {
        if (flags[i] == START) continue;
        a = points + i - 1;
        b = a + 1;
        if ((a->y > y) == (b->y > y)) continue;
        slope = (b->x - a->x) / (b->y - a->y);
        x = a->x + slope * (y - a->y);
        end = a->x + slope * (top - a->y);
        j = n++;
        while (j && (cuts[j-1].x > x ||
               (cuts[j-1].x == x && cuts[j-1].end > end))) {
            cuts[j] = cuts[j-1];
            --j;
        }
        cuts[j].x = x;
        cuts[j].end = end;
        cuts[j].winding = b->y > a->y ? 1 : -1;
    }
    return n;
}

/* A self-intersection changes the ordering inside a band. Split there,
 * then sort again on the next iteration. */
static double split(double y, double top, int n)
{
    double base, delta, t, fraction = 1;
    int i;

    for (i = 1; i < n; ++i) {
        delta = cuts[i-1].end - cuts[i].end;
        if (delta <= 0) continue;
        base = cuts[i].x - cuts[i-1].x;
        t = base / (base + delta);
        if (t > 1e-10 && t < fraction) fraction = t;
    }
    if (fraction == 1) return top;
    for (i = 0; i < n; ++i)
        cuts[i].end = cuts[i].x + fraction * (cuts[i].end - cuts[i].x);
    return y + fraction * (top - y);
}

const char *poly_draw(plot_t *out, const map_t *m, style_t *style,
                      const fill_t *fill, int pen, int method)
{
    point_t q[8];
    double y, top, max;
    int n, i, start = 0, winding;

    if (active) return "Unclosed polygon";
    if (!count || !pen) return NULL;
    if (method < 0) {
        for (i = 1; i < count; ++i) {
            if (!(i & 15) && out->cancel()) return "Cancelled";
            if (flags[i] != 1) continue;
            q[0] = points[i-1];
            q[1] = points[i];
            stroke(out, m, style, pen, q);
        }
        return NULL;
    }
    y = max = points[0].y;
    for (i = 1; i < count; ++i) {
        if (points[i].y < y) y = points[i].y;
        if (points[i].y > max) max = points[i].y;
    }
    while (y < max) {
        if (out->cancel()) return "Cancelled";
        top = max;
        for (i = 0; i < count; ++i)
            if (points[i].y > y && points[i].y < top) top = points[i].y;
        n = crossings(y, top);
        top = split(y, top, n);
        if (top <= y) return "Polygon precision limit";
        winding = 0;
        for (i = 0; i < n; ++i) {
            if (!winding) start = i;
            if (method) winding += cuts[i].winding;
            else winding ^= 1;
            if (winding) continue;
            q[0].x = cuts[start].x;   q[0].y = y;
            q[1].x = cuts[i].x;       q[1].y = y;
            q[2].x = cuts[i].end;     q[2].y = top;
            q[3].x = cuts[start].end; q[3].y = top;
            paint(out, m, style, fill, pen, q, 4);
        }
        y = top;
    }
    return NULL;
}
