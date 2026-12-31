#include <stdio.h>
#include "swscreen.h"
#include "swshape.h"
#include "swview.h"

#define MARKS 160
#define NOSE 16             /* steps from a ship's position to its nose */
#define ENLARGED 3          /* a ship is drawn this many times its size, to be seen
                             * on 200 lines; it still collides at its true size */
#define FLAME_STEPS 2       /* per unit of flame */
#define DOTS_SHIFT 5        /* an explosion shows size >> DOTS_SHIFT dots, */
#define FEWEST_DOTS 2       /* a quarter of the original's for the sake of speed */
#define STAR_REACH 16       /* the star's rays: up to 16 steps of up to 7 * 8 */

struct mark {
    int x0, y0, x1, y1;     /* pixels */
    char ink;
};

/* What is on the screen and what comes next, each in groups: the star,
 * then one group for each object. A group changes as a whole. */
#define GROUPS (OBJECTS + 1)

struct picture {
    struct mark mark[MARKS];
    int end[GROUPS];            /* one past the last mark of each group */
};

static struct picture pictures[2];
static struct picture *shown = &pictures[0], *coming = &pictures[1];
static int count;               /* marks in the coming picture so far */
static unsigned chance = 1;

static unsigned roll(void)
{
    chance ^= chance << 7;
    chance ^= chance >> 9;
    chance ^= chance << 8;
    return chance &= 0xffffu;
}

static void mark(int x0, int y0, int x1, int y1, enum ink ink)
{
    struct mark *m;

    if (count == MARKS)
        return;
    m = &coming->mark[count++];
    m->x0 = x0;
    m->y0 = y0;
    m->x1 = x1;
    m->y1 = y1;
    m->ink = ink;
}

static int same(const struct mark *a, const struct mark *b, int marks)
{
    for (; marks; marks--, a++, b++)
        if (a->x0 != b->x0 || a->y0 != b->y0 || a->x1 != b->x1 || a->y1 != b->y1
            || a->ink != b->ink)
            return 0;
    return 1;
}

static void draw(const struct mark *m, int marks, int erase)
{
    for (; marks; marks--, m++)
        screen_line(m->x0, m->y0, m->x1, m->y1, erase ? BLACK : (enum ink)m->ink);
}

/* Puts the coming picture in place of the shown one, group by group. */
static void show(void)
{
    struct picture *p;
    int group, was = 0, is = 0, were, are;

    for (group = 0; group < GROUPS; group++) {
        were = shown->end[group] - was;
        are = coming->end[group] - is;
        if (were != are || !same(&shown->mark[was], &coming->mark[is], are)) {
            draw(&shown->mark[was], were, 1);
            draw(&coming->mark[is], are, 0);
        }
        was += were;
        is += are;
    }
    p = shown;
    shown = coming;
    coming = p;
    count = 0;
}

static int quarter(long v)      /* a position in the units of the screen */
{
    return (int)(v >> 2);
}

/* A ship's outline as pixels from its position, for one heading. Working it
 * out costs a third of a frame on a PC/XT, and a ship mostly keeps its heading. */
struct pose {
    char known;
    unsigned angle;
    int back_x, back_y;         /* one enlarged step back, in 256ths of a pixel */
    int x[2][SHAPE_POINTS], y[2][SHAPE_POINTS];     /* each side */
};

static struct pose poses[SHIPS];

static void turn(struct pose *p, const struct shape *s, unsigned angle)
{
    int sin = part(sine(angle), 7), cos = part(cosine(angle), 7);
    int out_x = part(cos * screen_across(), 6) * ENLARGED;
    int out_y = -part(sin * screen_down(), 6) * ENLARGED;
    int k, side, out, back;

    p->known = 1;
    p->angle = angle;
    p->back_x = part(sin * screen_across(), 6) * ENLARGED;
    p->back_y = part(cos * screen_down(), 6) * ENLARGED;
    for (k = 0; k < s->count; k++) {
        back = s->back[k] - NOSE;
        for (side = 0; side < 2; side++) {
            out = side ? -s->out[k] : s->out[k];
            p->x[side][k] = part(back * p->back_x + out * out_x, 8);
            p->y[side][k] = part(back * p->back_y + out * out_y, 8);
        }
    }
}

static void ship(const struct game *g, int i)
{
    const struct shape *s = shape_of(i);
    const struct object *o = &g->object[i];
    struct pose *p = &poses[i];
    enum ink ink = i == 0 ? NEEDLE_INK : WEDGE_INK;
    int x = screen_x(quarter(o->x)), y = screen_y(quarter(o->y));
    int flame = g->ship[i].flame * FLAME_STEPS, side, k, back;

    if (!p->known || p->angle != g->ship[i].angle)
        turn(p, s, g->ship[i].angle);
    for (side = 0; side < 2; side++)
        for (k = 1; k < s->count; k++) {
            if (!s->joined[k])
                continue;
            if (side && s->out[k] == 0 && s->out[k - 1] == 0)
                continue;       /* on the axis: the other side drew it */
            mark(x + p->x[side][k - 1], y + p->y[side][k - 1],
                x + p->x[side][k], y + p->y[side][k], ink);
        }
    if (flame) {
        back = s->tail - NOSE;
        mark(x + part(back * p->back_x, 8), y + part(back * p->back_y, 8),
            x + part((back + flame) * p->back_x, 8),
            y + part((back + flame) * p->back_y, 8), BLAST_INK);
    }
}

static void dot(const struct object *o, enum ink ink)
{
    int x = screen_x(quarter(o->x)), y = screen_y(quarter(o->y));

    mark(x, y, x, y, ink);
}

static int pixels(int distance, int scale)      /* distance in quarter units */
{
    return distance < 0 ? -(int)((unsigned)(-distance >> 4) * scale >> 8)
        : (int)((unsigned)(distance >> 4) * scale >> 8);
}

/* v * 2^spread / 4 */
static int flung(int v, int spread)
{
    return spread >= 2 ? v * (1 << (spread - 2)) : v / (4 >> spread);
}

/* A cloud of dots: most near the middle, a few far out. */
static void cloud(const struct object *o)
{
    int dots = o->size >> DOTS_SHIFT, x, y, spread, bits;
    int middle_x = screen_x(quarter(o->x)), middle_y = screen_y(quarter(o->y));
    unsigned r;

    if (dots < FEWEST_DOTS)
        dots = FEWEST_DOTS;
    while (dots--) {
        spread = 0;
        for (bits = roll() & 0x1ff; bits; bits >>= 1)
            spread += bits & 1;
        r = roll();
        x = middle_x + pixels(flung((int)(r & 255) - 128, spread), screen_across());
        y = middle_y + pixels(flung((int)(r >> 8) - 128, spread), screen_down());
        mark(x, y, x, y, BLAST_INK);
    }
}

/* The star: a short line through the middle that changes every frame. */
static void star(void)
{
    unsigned r = roll();
    int reach = STAR_REACH - (int)(r >> 12);
    int x = (int)(r & 7) * 8 * reach, y = (int)(r >> 3 & 7) * 8 * reach;
    int middle_x = screen_x(0), middle_y = screen_y(0);

    if (r & 64)
        x = -x;
    x = pixels(x, screen_across());
    y = pixels(y, screen_down());
    mark(middle_x - x, middle_y - y, middle_x + x, middle_y + y, STAR_INK);
}

void view_open(void)
{
    int group;

    shapes_build();
    count = 0;
    for (group = 0; group < GROUPS; group++)
        shown->end[group] = 0;
    poses[0].known = poses[1].known = 0;
}

void view_draw(const struct game *g)
{
    const struct object *o;
    int i;

    if (!(g->switches & SW_NO_STAR))
        star();
    coming->end[0] = count;
    for (i = 0; i < OBJECTS; i++) {
        o = &g->object[i];
        switch (o->kind) {
        case SHIP: ship(g, i); break;
        case TORPEDO: dot(o, TORPEDO_INK); break;
        case EMERGING: dot(o, i == 0 ? NEEDLE_INK : WEDGE_INK); break;
        case EXPLOSION: cloud(o); break;
        }
        coming->end[i + 1] = count;
    }
    show();
}

void view_scores(const struct game *g)
{
    char text[8];

    sprintf(text, "%-3d", g->score[0] % 1000);
    screen_label(0, text, NEEDLE_INK);
    sprintf(text, "%3d", g->score[1] % 1000);
    screen_label(1, text, WEDGE_INK);
}
