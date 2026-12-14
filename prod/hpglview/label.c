/* Lay out lettering in plotter units, independently of user scaling.
 * Direction and its perpendicular form the local character axes. */
#include <math.h>
#include <string.h>
#include "font.h"
#include "label.h"

static char text[512];

void label_reset(label_t *l)
{
    l->width = 75;
    l->height = 108;
    l->run = 1;
    l->rise = 0;
    l->relative_size = l->relative_dir = 0;
    l->origin = 1;
}

const char *label_set(label_t *l, const char *cmd, const double *a, int n)
{
    if (cmd[0] == 'L') {
        if (!n) l->origin = 1;
        else {
            if (n != 1 || a[0] < 1 || a[0] > 21 || a[0] != (int)a[0] ||
                a[0] == 10 || a[0] == 20) return "Invalid LO";
            l->origin = (int)a[0];
        }
    } else if (cmd[0] == 'D') {
        if (n && (n != 2 || (!a[0] && !a[1]))) return "Invalid label direction";
        l->relative_dir = cmd[1] == 'R';
        l->run = n ? a[0] : 1;
        l->rise = n ? a[1] : 0;
    } else {
        if (n && (n != 2 || !a[0] || !a[1])) return "Invalid label size";
        l->relative_size = cmd[1] == 'R';
        if (l->relative_size) {
            l->width = n ? a[0] : 0.75;
            l->height = n ? a[1] : 1.5;
        } else {
            l->width = n ? a[0] * 400 : 75;
            l->height = n ? a[1] * 400 : 108;
        }
    }
    return NULL;
}

static void letter(const char *path, const point_t *base, const point_t *u,
                   const point_t *v, const map_t *m, plot_t *out, const ink_t *ink)
{
    int down = 0, x, y;
    point_t last, q[8];

    while (*path) {
        if (*path == ' ') {
            down = 0;
            ++path;
            continue;
        }
        x = *path++ - '0';
        y = *path++ - '2';
        if (down) q[0] = last;
        last.x = base->x + u->x * x + v->x * y;
        last.y = base->y + u->y * x + v->y * y;
        q[1] = last;
        if (down && map_clip(m, q, 2)) out->emit(q, 2, ink);
        down = 1;
    }
}

const char *label_draw(label_t *l, scan_t *s, const map_t *m, plot_t *out,
                       const ink_t *ink, double *x, double *y)
{
    double dx = m->p2.x - m->p1.x, dy = m->p2.y - m->p1.y;
    double w = l->width, h = l->height, r = l->run, t = l->rise;
    double len, a, b;
    point_t u, v, base, home;
    int i, j, col, row, origin;
    const char *error;

    error = scan_label(s, text, sizeof(text));
    if (error) return error;
    if (l->relative_size) {
        w *= dx / 100;
        h *= dy / 100;
    }
    if (l->relative_dir) {
        r *= dx;
        t *= dy;
    }
    len = sqrt(r * r + t * t);
    if (!len) return "Degenerate label direction";
    for (i = 0; i < m->rotation; i += 90) {
        a = r;
        r = -t;
        t = a;
    }
    u.x = r / len * w / 4;
    u.y = t / len * w / 4;
    v.x = -t / len * h / 6;
    v.y = r / len * h / 6;
    origin = (l->origin - 1) % 10;
    col = origin / 3;
    row = origin % 3;
    map_point(m, *x, *y, &home);
    base = home;
    for (i = 0; text[i]; ) {
        /* Align each carriage-return-delimited run independently. */
        for (j = i; text[j] && text[j] != '\r' && text[j] != '\n'; ++j)
            ;
        a = col * (3 * (j - i) - 1);
        b = row * 3;
        if (l->origin > 10 && l->origin < 20) {
            a += col - 1;
            b += row - 1;
        }
        base.x = home.x - a * u.x - b * v.x;
        base.y = home.y - a * u.y - b * v.y;
        for (; i < j; ++i) {
            if (!(i & 7) && out->cancel()) return "Cancelled";
            if (ink->number) letter(glyph(text[i]), &base, &u, &v, m, out, ink);
            base.x += 6 * u.x;
            base.y += 6 * u.y;
        }
        if (text[i] == '\r') {
            base = home;
            ++i;
        }
        if (text[i] == '\n') {
            home.x -= 10 * v.x;
            home.y -= 10 * v.y;
            base = home;
            ++i;
        }
    }
    map_inverse(m, &base, x, y);
    return NULL;
}
