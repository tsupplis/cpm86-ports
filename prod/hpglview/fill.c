/* Clip an infinite family of parallel lines against each convex piece.
 * A common origin keeps stripes aligned across wedge and polygon seams. */
#include <math.h>
#include "fill.h"

void fill_reset(fill_t *f)
{
    f->type = 1;
    f->spacing = f->angle = 0;
    f->scaled = 0;
}

const char *fill_set(fill_t *f, const map_t *m, double *a, int n)
{
    double dx, dy;

    if (!n) {
        fill_reset(f);
        return NULL;
    }
    if (n > 3 || a[0] < 1 || a[0] > 4 || a[0] != (int)a[0])
        return "Invalid fill type";
    f->type = (int)a[0];
    if (f->type < 3) return NULL;
    f->angle = n == 3 ? a[2] : 0;
    f->spacing = n >= 2 ? a[1] : 0;
    if (f->spacing < 0) return "Invalid hatch spacing";
    f->scaled = m->scaled && f->spacing != 0;
    if (!f->spacing) {
        dx = m->p2.x - m->p1.x;
        dy = m->p2.y - m->p1.y;
        f->spacing = sqrt(dx * dx + dy * dy) / 100;
    }
    if (!f->spacing) return "Invalid hatch spacing";
    return NULL;
}

static void hatch(plot_t *out, const map_t *m, style_t *style, int pen,
                  point_t *v, int n, double angle, double spacing)
{
    double c = cos(angle), s = sin(angle), u[4], h[4];
    double low, high, start, level, t, x, left, right;
    point_t q[8];
    int i, j, k, found;

    for (i = 0; i < n; ++i) {
        u[i] = v[i].x * c + v[i].y * s;
        h[i] = v[i].y * c - v[i].x * s;
        if (!i || h[i] < low) low = h[i];
        if (!i || h[i] > high) high = h[i];
    }
    start = floor(low / spacing) * spacing;
    for (k = 0; k <= 1025; ++k) {
        level = start + k * spacing;
        if (level > high) break;
        if (!(k & 15) && out->cancel()) return;
        found = 0;
        for (i = 0, j = n - 1; i < n; j = i++) {
            if ((h[i] > level) == (h[j] > level)) continue;
            t = (level - h[i]) / (h[j] - h[i]);
            x = u[i] + t * (u[j] - u[i]);
            if (!found || x < left) left = x;
            if (!found || x > right) right = x;
            found = 1;
        }
        if (found && left < right) {
            q[0].x = left * c - level * s;
            q[0].y = left * s + level * c;
            q[1].x = right * c - level * s;
            q[1].y = right * s + level * c;
            style->phase = 0;
            stroke(out, m, style, pen, q);
        }
    }
}

void paint(plot_t *out, const map_t *m, style_t *style, const fill_t *f,
           int pen, point_t *v, int n)
{
    double spacing, angle, saved;
    int i;

    spacing = f->spacing;
    if (f->scaled && m->scaled) spacing *= fabs(m->scale.x);
    if (f->type < 3 || spacing <= 0) {
        solid(out, m, style->pens + pen, v, n);
        return;
    }
    /* Beyond the raster resolution, use a solid piece instead of
     * truncating the hatch halfway across a dense plot. */
    for (i = 1; i < n; ++i)
        if (fabs(v[i].x - v[0].x) + fabs(v[i].y - v[0].y) > spacing * 512) {
            solid(out, m, style->pens + pen, v, n);
            return;
        }
    saved = style->phase;
    angle = (f->angle + m->rotation) * 0.017453292519943295;
    hatch(out, m, style, pen, v, n, angle, spacing);
    if (f->type == 4)
        hatch(out, m, style, pen, v, n, angle + 1.5707963267948966, spacing);
    style->phase = saved;
}
