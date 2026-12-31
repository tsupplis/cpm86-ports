/* Pen attributes are in plotter space. Apply them before projecting to
 * the raster so zoom and aspect correction affect marks and gaps alike. */
#include <math.h>
#include <string.h>
#include "style.h"

#define SOLID 9

static void standard(pattern_t *p, int index)
{
    static const unsigned char sizes[] = {2, 2, 2, 4, 4, 6, 6, 8};
    static const unsigned char gaps[8][8] = {
        {0, 100}, {50, 50}, {70, 30}, {80, 10, 0, 10},
        {70, 10, 10, 10}, {50, 10, 10, 10, 10, 10},
        {70, 10, 0, 10, 0, 10}, {50, 10, 0, 10, 10, 10, 0, 10}
    };
    int i;

    p->count = sizes[index];
    for (i = 0; i < p->count; ++i) p->gap[i] = gaps[index][i] / 100.0;
}

void style_reset(style_t *s)
{
    int i;

    for (i = 0; i < 256; ++i) {
        s->pens[i].number = i;
        s->pens[i].width = 0;
        s->pens[i].red = -1;
    }
    for (i = 0; i < 8; ++i) standard(&s->pattern[i], i);
    s->type = s->saved_type = SOLID;
    s->length = 4;
    s->phase = 0;
    s->absolute = 0;
}

void style_reset_phase(style_t *s)
{
    s->saved_type = SOLID;
    s->phase = 0;
}

static int integer(double x, int low, int high)
{
    return x >= low && x <= high && x == (int)x;
}

static const char *define(pattern_t *table, double *a, int n)
{
    int i, k;
    double sum = 0;
    pattern_t *p;

    if (!n) {
        for (i = 0; i < 8; ++i) standard(table + i, i);
        return NULL;
    }
    if (!integer(fabs(a[0]), 1, 8)) return "Invalid UL index";
    k = (int)fabs(a[0]) - 1;
    p = table + k;
    if (n == 1) {
        standard(p, k);
        return NULL;
    }
    for (i = 1; i < n; ++i) {
        if (a[i] < 0 || a[i] > 32767) return "Invalid UL gap";
        sum += a[i];
    }
    if (!sum) return "Empty UL pattern";
    p->count = n - 1;
    for (i = 1; i < n; ++i) p->gap[i-1] = a[i] / sum;
    return NULL;
}

const char *style_set(style_t *s, const char *cmd, double *a, int n,
                      double x, double y)
{
    int i;
    double width;
    ink_t *ink;

    /* LT; suspends a pattern. LT99 can resume it, including the unused
     * part of a fixed cycle, if the intervening solid path returns here. */
    if (!strcmp(cmd, "LT") && n == 1 && a[0] == 99) {
        if (s->type == SOLID && s->saved_type != SOLID &&
            x == s->saved_x && y == s->saved_y) {
            s->type = s->saved_type;
            s->phase = s->saved_phase;
        }
        return NULL;
    }
    if (!strcmp(cmd, "LT") && !n) {
        if (s->type != SOLID) {
            s->saved_type = s->type;
            s->saved_phase = s->phase;
            s->saved_x = x;
            s->saved_y = y;
        }
        s->type = SOLID;
        s->phase = 0;
        return NULL;
    }
    if (strcmp(cmd, "PC")) s->saved_type = SOLID;
    if (!strcmp(cmd, "PC")) {
        if (n && !integer(a[0], 0, 255)) return "Invalid PC pen";
        if (!n) {
            for (i = 0; i < 256; ++i) s->pens[i].red = -1;
            return NULL;
        }
        ink = s->pens + (int)a[0];
        if (n == 1) ink->red = -1;
        else {
            if (n != 4) return "Invalid PC";
            for (i = 1; i < 4; ++i)
                if (a[i] < 0 || a[i] > 255) return "Invalid RGB";
            ink->red = (int)a[1];
            ink->green = (int)a[2];
            ink->blue = (int)a[3];
        }
    } else if (!strcmp(cmd, "PW")) {
        if (n > 2 || (n && (a[0] < 0 || a[0] > 32767))) return "Invalid PW";
        width = n ? a[0] * 40.0 : 14.0;
        if (n == 2) {
            if (!integer(a[1], 0, 255)) return "Invalid PW pen";
            s->pens[(int)a[1]].width = width;
        } else
            for (i = 0; i < 256; ++i) s->pens[i].width = width;
    } else if (!strcmp(cmd, "UL"))
        return define(s->pattern, a, n);
    else {
        if (n > 3 || (n && !integer(a[0], -8, 8))) return "Invalid LT";
        if (n >= 2 && a[1] <= 0) return "Invalid LT length";
        if (n == 3 && !integer(a[2], 0, 1)) return "Invalid LT mode";
        s->type = (int)a[0];
        if (n >= 2) s->length = a[1];
        if (n == 3) s->absolute = (int)a[2];
        s->phase = 0;
    }
    return NULL;
}

void solid(plot_t *out, const map_t *map, const ink_t *ink, point_t *v, int n)
{
    n = map_clip(map, v, n);
    if (n) out->emit(v, n, ink);
}

static double distance(double dx, double dy)
{
    return sqrt(dx * dx + dy * dy);
}

/* Expand wide strokes into flat-ended quads before clipping. Working
 * storage includes room for all four extra clip intersections. */
static void mark(plot_t *out, const map_t *map, const ink_t *ink,
                 point_t *v, double dx, double dy, double length,
                 double start, double end)
{
    point_t q[8];
    double nx, ny, half = ink->width * 0.5;

    /* Most strokes are whole. Do not multiply by zero and one. */
    q[0] = *v;
    if (start != 0.0) {
        q[0].x += dx * start;
        q[0].y += dy * start;
    }
    q[1].x = v->x + (end == 1.0 ? dx : dx * end);
    q[1].y = v->y + (end == 1.0 ? dy : dy * end);
    if (!half) {
        solid(out, map, ink, q, 2);
        return;
    }
    if (!length || start == end) {
        nx = 0;
        ny = half;
        q[0].x -= half;
        q[1].x += half;
    } else {
        nx = -dy * half / length;
        ny = dx * half / length;
    }
    q[2].x = q[1].x - nx;
    q[2].y = q[1].y - ny;
    q[3].x = q[0].x - nx;
    q[3].y = q[0].y - ny;
    q[0].x += nx;
    q[0].y += ny;
    q[1].x += nx;
    q[1].y += ny;
    solid(out, map, ink, q, 4);
}

void stroke(plot_t *out, const map_t *m, style_t *s, int pen, point_t *v)
{
    const ink_t *ink = s->pens + pen;
    double dx, dy, len, period, pos, end, cycles;
    int i, repeats = 0;
    pattern_t *p;

    if (s->type == SOLID && !ink->width) {
        solid(out, m, ink, v, 2);
        return;
    }
    dx = v[1].x - v[0].x;
    dy = v[1].y - v[0].y;
    len = distance(dx, dy);
    if (s->type == SOLID || !s->type || !len) {
        mark(out, m, ink, v, dx, dy, len, s->type ? 0.0 : 1.0, 1.0);
        return;
    }
    period = s->absolute ? s->length * 40.0 :
             distance(m->p2.x - m->p1.x, m->p2.y - m->p1.y) * s->length / 100;
    /* Bound work on extreme plots where gaps are smaller than a pixel. */
    if (period <= 0 || len > 1024.0 * period) {
        mark(out, m, ink, v, dx, dy, len, 0.0, 1.0);
        return;
    }
    p = &s->pattern[(s->type < 0 ? -s->type : s->type) - 1];
    if (s->type < 0) {
        cycles = floor(len / period + 0.5);
        period = cycles < 1 ? len : len / cycles;
    }
    pos = -s->phase * period;
    /* Avoid a spurious mark when sqrt or successive additions place a
     * cycle boundary a fraction of a plotter unit before the endpoint. */
    while (pos < len * (1.0 - 1e-10)) {
        if (++repeats == 8) {
            if (out->cancel()) return;
            repeats = 0;
        }
        for (i = 0; i < p->count; ++i) {
            end = pos + period * p->gap[i];
            if (!(i & 1) && (end > 0 || (pos == 0 && end == 0)) &&
                pos < len * (1.0 - 1e-10))
                mark(out, m, ink, v, dx, dy, len,
                     pos < 0 ? 0.0 : pos / len, end > len ? 1.0 : end / len);
            pos = end;
        }
    }
    if (s->type > 0) {
        s->phase = 1.0 - (pos - len) / period;
        if (s->phase < 1e-8 || s->phase > 1.0 - 1e-8) s->phase = 0;
    }
}
