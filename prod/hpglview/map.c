/* A standalone plot has no printer page. Use a landscape A4 reference
 * frame at 40 units/mm for IR and RO. Only an explicit IW clips ink. */
#include <math.h>
#include <string.h>
#include "map.h"

#define PAGE_X 11880.0
#define PAGE_Y 8400.0

void map_reset(map_t *m)
{
    memset(m, 0, sizeof(*m));
    m->p2.x = PAGE_X;
    m->p2.y = PAGE_Y;
    m->scale.x = m->scale.y = 1.0;
}

static void rotate(const map_t *m, double x, double y, point_t *v)
{
    switch (m->rotation) {
    case 90:  v->x = PAGE_X - y; v->y = x; break;
    case 180: v->x = PAGE_X - x; v->y = PAGE_Y - y; break;
    case 270: v->x = y; v->y = PAGE_Y - x; break;
    default:  v->x = x; v->y = y; break;
    }
}

void map_point(const map_t *m, double x, double y, point_t *v)
{
    if (m->scaled) {
        x = m->offset.x + x * m->scale.x;
        y = m->offset.y + y * m->scale.y;
    }
    rotate(m, x, y, v);
}

/* The pen remains on the paper when the coordinate system changes. */
void map_inverse(const map_t *m, const point_t *v, double *x, double *y)
{
    switch (m->rotation) {
    case 90:  *x = v->y; *y = PAGE_X - v->x; break;
    case 180: *x = PAGE_X - v->x; *y = PAGE_Y - v->y; break;
    case 270: *x = PAGE_Y - v->y; *y = v->x; break;
    default:  *x = v->x; *y = v->y; break;
    }
    if (m->scaled) {
        *x = (*x - m->offset.x) / m->scale.x;
        *y = (*y - m->offset.y) / m->scale.y;
    }
}

static void window(map_t *m)
{
    point_t a, b;

    if (m->tracking) {
        map_point(m, m->window[0], m->window[1], &a);
        map_point(m, m->window[2], m->window[3], &b);
    } else {
        rotate(m, m->window[0], m->window[1], &a);
        rotate(m, m->window[2], m->window[3], &b);
    }
    m->low.x = a.x < b.x ? a.x : b.x;
    m->low.y = a.y < b.y ? a.y : b.y;
    m->high.x = a.x > b.x ? a.x : b.x;
    m->high.y = a.y > b.y ? a.y : b.y;
}

static int rescale(map_t *m)
{
    double *a = m->sc;
    double dx = m->p2.x - m->p1.x, dy = m->p2.y - m->p1.y;
    double sx, sy, ox = m->p1.x, oy = m->p1.y;

    if (a[4] == 2) {
        sx = a[1];
        sy = a[3];
    } else {
        if (a[0] == a[1] || a[2] == a[3]) return 0;
        sx = dx / (a[1] - a[0]);
        sy = dy / (a[3] - a[2]);
        if (a[4] == 1) {
            /* Preserve reversed axes while sharing the smaller scale. */
            if (fabs(sx) > fabs(sy)) sx = sx < 0 ? -fabs(sy) : fabs(sy);
            else sy = sy < 0 ? -fabs(sx) : fabs(sx);
            ox += (dx - sx * (a[1] - a[0])) * a[5] / 100.0;
            oy += (dy - sy * (a[3] - a[2])) * a[6] / 100.0;
        }
    }
    if (!sx || !sy) return 0;
    m->scale.x = sx;
    m->scale.y = sy;
    m->offset.x = ox - a[0] * sx;
    m->offset.y = oy - a[2] * sy;
    return 1;
}

const char *map_set(map_t *m, const char *cmd, double *a, int n,
                    double *x, double *y)
{
    point_t pos;
    int swap = m->rotation == 90 || m->rotation == 270;
    double w = swap ? PAGE_Y : PAGE_X, h = swap ? PAGE_X : PAGE_Y;

    map_point(m, *x, *y, &pos);
    if (!strcmp(cmd, "IW")) {
        if (n && n != 4) return "Invalid IW";
        m->clip = n != 0;
        m->tracking = n && m->scaled;
        if (n) {
            memcpy(m->window, a, sizeof(m->window));
            window(m);
        }
        return NULL;
    }
    if (!strcmp(cmd, "RO")) {
        if (!n) a[0] = 0;
        if (n > 1 || (a[0] != 0 && a[0] != 90 && a[0] != 180 && a[0] != 270))
            return "Invalid RO";
        m->rotation = (int)a[0];
    } else if (!strcmp(cmd, "SC")) {
        if (n && (n < 4 || n > 7)) return "Invalid SC";
        /* SC freezes a scaled window in local plotter units. Keep the
         * pre-rotation corners so a later RO still rotates that window. */
        if (m->tracking) {
            m->window[0] = m->offset.x + m->window[0] * m->scale.x;
            m->window[1] = m->offset.y + m->window[1] * m->scale.y;
            m->window[2] = m->offset.x + m->window[2] * m->scale.x;
            m->window[3] = m->offset.y + m->window[3] * m->scale.y;
            m->tracking = 0;
        }
        m->scaled = n != 0;
        if (n) {
            if (n == 4) a[4] = 0;
            if (n < 6) a[5] = 50;
            if (n < 7) a[6] = 50;
            if ((a[4] != 0 && a[4] != 1 && a[4] != 2) ||
                (n > 5 && a[4] != 1) || a[5] < 0 || a[5] > 100 ||
                a[6] < 0 || a[6] > 100) return "Invalid SC";
            memcpy(m->sc, a, sizeof(m->sc));
        }
    } else {
        if (n && n != 2 && n != 4) return "Invalid scaling points";
        if (!n) {
            a[0] = a[1] = 0;
            a[2] = w;
            a[3] = h;
        } else if (cmd[1] == 'R') {
            a[0] *= w / 100.0;
            a[1] *= h / 100.0;
            if (n == 4) {
                a[2] *= w / 100.0;
                a[3] *= h / 100.0;
            }
        }
        if (n == 2) {
            a[2] = a[0] + (m->p2.x - m->p1.x);
            a[3] = a[1] + (m->p2.y - m->p1.y);
        }
        m->p1.x = a[0];
        m->p1.y = a[1];
        m->p2.x = a[2];
        m->p2.y = a[3];
    }
    if (m->scaled && !rescale(m)) return "Degenerate scale";
    if (m->clip) window(m);
    map_inverse(m, &pos, x, y);
    return NULL;
}

/* Signed distance to one of the four window boundaries. */
static double side(const map_t *m, const point_t *v, int edge)
{
    switch (edge) {
    case 0: return v->x - m->low.x;
    case 1: return m->high.x - v->x;
    case 2: return v->y - m->low.y;
    default: return m->high.y - v->y;
    }
}

/* Clip open segments or closed convex triangles/quads, one edge at a
 * time. Each edge can add at most one vertex to a convex polygon. */
int map_clip(const map_t *m, point_t *v, int n)
{
    point_t tmp[8], *a, *b;
    double da, db, t;
    int edge, i, count, line = n == 2;

    if (!m->clip) return n;
    for (edge = 0; edge < 4; ++edge) {
        count = 0;
        a = line ? v : v + n - 1;
        da = side(m, a, edge);
        if (line && da >= 0) tmp[count++] = *a;
        for (i = line; i < n; ++i) {
            b = v + i;
            db = side(m, b, edge);
            if ((da < 0) != (db < 0)) {
                t = da / (da - db);
                /* Pin the clipped axis to the exact boundary. Roundoff on
                 * a horizontal edge can otherwise cost half a raster row. */
                if (edge < 2) {
                    tmp[count].x = edge ? m->high.x : m->low.x;
                    tmp[count].y = a->y + t * (b->y - a->y);
                } else {
                    tmp[count].x = a->x + t * (b->x - a->x);
                    tmp[count].y = edge == 2 ? m->low.y : m->high.y;
                }
                ++count;
            }
            if (db >= 0) tmp[count++] = *b;
            a = b;
            da = db;
        }
        if (count < (line ? 2 : 3)) return 0;
        n = count;
        memcpy(v, tmp, n * sizeof(*v));
    }
    return n;
}
