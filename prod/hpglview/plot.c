/* Interpret plotter motion independently of screen units and hardware.
 * Both passes emit the same clipped geometry. Keep the two large tables
 * out of the 8086 stack. Only one plot is open at a time. */
#include <math.h>
#include <string.h>
#include "pe.h"
#include "style.h"
#include "bezier.h"
#include "label.h"
#include "polygon.h"

#define RADIANS 0.017453292519943295

typedef struct {
    double x, y;
    int relative, down, pen;
    int mapped;  /* At holds the mapped position. Each command starts anew. */
    point_t at;
    plot_t *out;
} pen_t;

static map_t map;
static style_t style;
static label_t label;
static fill_t brush;

static void reset(pen_t *p)
{
    p->x = p->y = 0.0;
    p->relative = p->down = 0;
    p->pen = 1;
    p->mapped = 0;
    map_reset(&map);
    style_reset(&style);
    label_reset(&label);
    fill_reset(&brush);
    poly_reset();
}

/* Strokes usually continue from the last one. Mapping is slow without a
 * coprocessor, so map each position once. */
static void position(pen_t *p, point_t *v)
{
    if (!p->mapped) map_point(&map, p->x, p->y, &p->at);
    p->mapped = 1;
    *v = p->at;
}

static void move(pen_t *p, double x, double y)
{
    point_t v[8];

    if (poly_active()) {
        poly_add(&map, x, y, p->down);
        p->mapped = 0;
    } else if (p->down && p->pen) {
        position(p, v);
        map_point(&map, x, y, v + 1);
        p->at = v[1];
        stroke(p->out, &map, &style, p->pen, v);
    } else p->mapped = 0;
    p->x = x;
    p->y = y;
}

/* A filled wedge is a fan of clipped triangles. No vertex list grows
 * with the number of chords, even for a 360-degree sweep. */
static void chord(pen_t *p, const point_t *centre, double x, double y, int fill)
{
    point_t v[8];

    if (!fill) {
        move(p, x, y);
        return;
    }
    v[0] = *centre;
    position(p, v + 1);
    map_point(&map, x, y, v + 2);
    p->at = v[2];
    paint(p->out, &map, &style, &brush, p->pen, v, 3);
    p->x = x;
    p->y = y;
}

static const char *arc(pen_t *p, double cx, double cy, double sweep,
                       double step, int fill)
{
    double x = p->x - cx, y = p->y - cy;
    double dx = x, dy = y, next, c, s, angle;
    point_t centre;
    int count = 0, sure;

    if (sweep < -360.0 || sweep > 360.0) return "Arc exceeds one turn";
    if (step < 0.5 || step > 180.0) return "Invalid chord angle";
    if (sweep < 0.0) step = -step;
    angle = step * RADIANS;
    c = cos(angle);
    s = sin(angle);
    if (fill) map_point(&map, cx, cy, &centre);
    /* The exact end test costs a multiplication. It matters only near the
     * end, because rounding cannot move the quotient by a whole step. */
    sure = (int)fabs(sweep / step) - 1;
    while (count + 1 < sure || fabs((count + 1) * step) < fabs(sweep)) {
        if (!(count++ & 7) && p->out->cancel()) return "Cancelled";
        next = dx * c - dy * s;
        dy = dx * s + dy * c;
        dx = next;
        /* LT0 marks the command endpoint, not construction vertices. */
        if (fill || style.type || poly_active()) chord(p, &centre, cx + dx, cy + dy, fill);
    }
    /* Use the original radius to avoid accumulating endpoint drift. */
    if (fabs(sweep) == 360.0)
        chord(p, &centre, cx + x, cy + y, fill);
    else if (sweep != 0.0) {
        angle = sweep * RADIANS;
        c = cos(angle);
        s = sin(angle);
        chord(p, &centre, cx + x * c - y * s, cy + x * s + y * c, fill);
    }
    return NULL;
}

static void rectangle(pen_t *p, double x, double y, int fill)
{
    point_t v[8];
    double x0 = p->x, y0 = p->y;

    if (fill) {
        map_point(&map, x0, y0, v);
        map_point(&map, x, y0, v + 1);
        map_point(&map, x, y, v + 2);
        map_point(&map, x0, y, v + 3);
        paint(p->out, &map, &style, &brush, p->pen, v, 4);
    } else {
        move(p, x, y0);
        move(p, x, y);
        move(p, x0, y);
        move(p, x0, y0);
    }
}

/* Only AA and AR change the current position. Other primitives operate
 * with a temporary pen and leave the original up/down state intact. */
static const char *shape(pen_t *p, const char *cmd, double *a, int n)
{
    pen_t copy;
    double angle, x, y;
    const char *error;

    if (cmd[0] == 'A') {
        if (n < 3 || n > 4) return "Incomplete or invalid arc";
        if (cmd[1] == 'R') {
            a[0] += p->x;
            a[1] += p->y;
        }
        return arc(p, a[0], a[1], a[2], n == 4 ? a[3] : 5.0, 0);
    }
    copy = *p;
    copy.down = 1;
    if (cmd[0] == 'C') {
        if (n < 1 || n > 2) return "Invalid CI";
        copy.x += a[0];
        /* CI traces a separate contour. The centre is never a vertex. */
        if (poly_active()) {
            error = poly_mode(1, &map, p->x, p->y, p->down);
            if (error) return error;
            poly_add(&map, copy.x, copy.y, 0);
        }
        error = arc(&copy, p->x, p->y, a[0] < 0 ? -360.0 : 360.0,
                    n == 2 ? a[1] : 5.0, 0);
        if (error || !poly_active()) return error;
        return poly_mode(1, &map, p->x, p->y, p->down);
    }
    if (cmd[1] == 'A' || cmd[1] == 'R') {
        if (n != 2) return "Invalid rectangle";
        if (cmd[1] == 'R') {
            a[0] += p->x;
            a[1] += p->y;
        }
        if (p->pen) rectangle(&copy, a[0], a[1], cmd[0] == 'R');
        return NULL;
    }
    if (n < 3 || n > 4) return "Invalid wedge";
    if (!p->pen) return NULL;
    angle = a[1] * RADIANS;
    x = p->x + a[0] * cos(angle);
    y = p->y + a[0] * sin(angle);
    copy.down = cmd[0] == 'E';
    move(&copy, x, y);
    error = arc(&copy, p->x, p->y, a[2], n == 4 ? a[3] : 5.0, cmd[0] == 'W');
    if (!error && copy.down) move(&copy, p->x, p->y);
    return error;
}

static const char *motion(scan_t *s, pen_t *p, const char *cmd)
{
    double x, y;
    int moved = 0;

    if (cmd[1] == 'A') p->relative = 0;
    else if (cmd[1] == 'R') p->relative = 1;
    else p->down = cmd[1] == 'D';
    if (!p->down) style.phase = 0;
    while (scan_number(s, &x)) {
        if (!scan_number(s, &y))
            return s->error ? s->error : "Missing Y coordinate";
        if (p->relative) {
            x += p->x;
            y += p->y;
        }
        moved = 1;
        move(p, x, y);
    }
    if (!moved && !poly_active() && !s->error && cmd[1] == 'D') move(p, p->x, p->y);
    return s->error;
}

/* PE has its own positioning mode. Only the last point, pen selection
 * and pen height survive it. Polygon mode ignores embedded pen changes. */
static const char *encoded(scan_t *s, pen_t *p)
{
    pe_t pe;
    int event;

    pe_start(&pe);
    while ((event = pe_next(&pe, s)) != PE_END) {
        if (event == PE_PEN) {
            if (!poly_active()) p->pen = pe.pen;
            continue;
        }
        if (!pe.absolute) {
            pe.x += p->x;
            pe.y += p->y;
        }
        /* A negative fractional shift or a relative move may overflow
         * the plotter range even when both input words were valid. */
        if (pe.x < -1073741824.0 || pe.x > 1073741823.0 ||
            pe.y < -1073741824.0 || pe.y > 1073741823.0)
            return "PE position out of range";
        p->down = pe.down;
        if (!p->down) style.phase = 0;
        move(p, pe.x, pe.y);
    }
    return s->error;
}

static void curve_step(void *context, double x, double y)
{
    move((pen_t *)context, x, y);
}

/* BR coordinates share a base within each group of six. Only the next
 * group sees the endpoint of the preceding cubic. */
static const char *curves(scan_t *s, pen_t *p, int relative)
{
    double a[6];
    int i, any = 0;

    while (scan_number(s, a)) {
        for (i = 1; i < 6; ++i)
            if (!scan_number(s, a + i))
                return s->error ? s->error : "Incomplete Bezier";
        if (relative)
            for (i = 0; i < 6; i += 2) {
                a[i] += p->x;
                a[i+1] += p->y;
            }
        if (p->out->cancel()) return "Cancelled";
        if (poly_active() || (p->down && style.type))
            bezier(p, curve_step, p->x, p->y, a);
        else move(p, a[4], a[5]);
        any = 1;
    }
    if (s->error) return s->error;
    return any ? NULL : "Missing Bezier";
}

/* Motion, labels and curves stream separately. UL has the largest
 * fixed list, with one index followed by up to twenty lengths. */
static const char *command(scan_t *s, pen_t *p, const char *cmd)
{
    double a[21], extra;
    int n = 0;
    enum { MOTION, MAP, STYLE, SHAPE, CONTROL, TEXT, POLYGON, UNKNOWN };
    static const char *groups[] = {
        "PA PR PU PD", "IP IR SC RO IW", "PW PC LT UL",
        "CI AA AR EA ER RA RR EW WG", "IN SP", "SI SR DI DR LO", "PM FP EP FT"
    };
    int group;

    p->mapped = 0;
    if (poly_active() && !strstr("PA PR PD PU PE AA AR BZ BR CI PM IN", cmd))
        return "Invalid command in polygon";
    if (!strcmp(cmd, "PE")) return encoded(s, p);
    if (!strcmp(cmd, "LB"))
        return label_draw(&label, s, &map, p->out, &style.pens[p->pen], &p->x, &p->y);
    if (!strcmp(cmd, "DT")) return scan_dt(s);
    if (!strcmp(cmd, "BZ") || !strcmp(cmd, "BR"))
        return curves(s, p, cmd[1] == 'R');
    for (group = MOTION; group < UNKNOWN; ++group)
        if (strstr(groups[group], cmd)) break;
    if (group == UNKNOWN) {
        if (!p->out->skipped[0]) strcpy(p->out->skipped, cmd);
        scan_skip(s, cmd);
        return s->error;
    }
    if (group == MOTION) return motion(s, p, cmd);
    while (n < 21 && scan_number(s, &a[n])) ++n;
    if (n == 21 && scan_number(s, &extra)) return "Too many parameters";
    if (s->error) return s->error;
    switch (group) {
    case POLYGON:
        if (!strcmp(cmd, "FT")) return fill_set(&brush, &map, a, n);
        if (!n) a[0] = 0;
        if (n > 1 || a[0] < 0 || a[0] > 2 || a[0] != (int)a[0])
            return "Invalid polygon parameter";
        if (!strcmp(cmd, "PM"))
            return poly_mode((int)a[0], &map, p->x, p->y, p->down);
        if (a[0] > 1 || (cmd[0] == 'E' && n)) return "Invalid polygon method";
        return poly_draw(p->out, &map, &style, &brush, p->pen,
                         cmd[0] == 'E' ? -1 : (int)a[0]);
    case TEXT: return label_set(&label, cmd, a, n);
    case MAP:
        if (strcmp(cmd, "IW")) style_reset_phase(&style);
        return map_set(&map, cmd, a, n, &p->x, &p->y);
    case STYLE: return style_set(&style, cmd, a, n, p->x, p->y);
    case SHAPE: return shape(p, cmd, a, n);
    }
    if (cmd[0] == 'I') {
        if (n) return "Invalid IN";
        reset(p);
        s->terminator = 3;
        s->print_end = 0;
    } else {
        if (!n) a[0] = 0;
        if (n > 1 || a[0] < 0 || a[0] > 255 || a[0] != (int)a[0])
            return "Invalid pen";
        p->pen = (int)a[0];
    }
    return NULL;
}

const char *plot_read(FILE *file, plot_t *output)
{
    pen_t p;
    scan_t s;
    char cmd[3];
    const char *error;

    p.out = output;
    reset(&p);
    output->skipped[0] = 0;
    scan_start(&s, file, output->cancel);
    while (scan_command(&s, cmd)) {
        error = command(&s, &p, cmd);
        if (error) return error;
    }
    if (!s.error && poly_active()) return "Unclosed polygon";
    return s.error;
}
