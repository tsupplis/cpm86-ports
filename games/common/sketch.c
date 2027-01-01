#include "sketch.h"

struct mark {
    int x0, y0, x1, y1;
    char ink;
};

struct box {
    int left, top, right, bottom;   /* nothing when left > right */
};

struct picture {
    struct mark mark[SKETCH_LINES];
    int end[SKETCH_GROUPS];     /* one past the last mark of each group */
    struct box box[SKETCH_GROUPS];  /* around the marks of each group */
};

static struct picture pictures[2];
static struct picture *shown = &pictures[0], *coming = &pictures[1];
static int count, groups;       /* of the coming picture so far */
static const struct box nothing = { 1, 0, 0, 0 };
static void (*draw_line)(int x0, int y0, int x1, int y1, int ink);

void sketch_open(void (*line)(int x0, int y0, int x1, int y1, int ink))
{
    int group;

    draw_line = line;
    count = groups = 0;
    for (group = 0; group < SKETCH_GROUPS; group++) {
        shown->end[group] = 0;
        shown->box[group] = nothing;
    }
}

/* Makes a box hold a point. */
#define GROW(box, x, y) \
    do { \
        if ((x) < (box).left) (box).left = (x); \
        if ((x) > (box).right) (box).right = (x); \
        if ((y) < (box).top) (box).top = (y); \
        if ((y) > (box).bottom) (box).bottom = (y); \
    } while (0)

void sketch_line(int x0, int y0, int x1, int y1, int ink)
{
    struct mark *m;

    if (count == SKETCH_LINES)
        return;
    m = &coming->mark[count++];
    m->x0 = x0;
    m->y0 = y0;
    m->x1 = x1;
    m->y1 = y1;
    m->ink = ink;
}

void sketch_group(void)
{
    register const struct mark *m, *end = &coming->mark[count];
    struct box box;

    if (groups == SKETCH_GROUPS)
        return;
    m = &coming->mark[groups ? coming->end[groups - 1] : 0];
    if (m == end)
        box = nothing;
    else {
        box.left = box.right = m->x0;
        box.top = box.bottom = m->y0;
        for (; m < end; m++) {
            GROW(box, m->x0, m->y0);
            GROW(box, m->x1, m->y1);
        }
    }
    coming->box[groups] = box;
    coming->end[groups++] = count;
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
        draw_line(m->x0, m->y0, m->x1, m->y1, erase ? 0 : m->ink);
}

#define OVERLAP(a, b) \
    ((a).left <= (b).right && (b).left <= (a).right \
        && (a).top <= (b).bottom && (b).top <= (a).bottom)

/* Whether an erasure went over what the screen shows of a group: any for a
 * group that was left alone, a later one for a group that was drawn. */
static int holed(int group, int drawn, const unsigned char *erased, int erasures)
{
    const struct box *box = &coming->box[group], *hole;
    int i;

    for (i = 0; i < erasures; i++) {
        hole = &shown->box[erased[i]];
        if (erased[i] != group && (!drawn || erased[i] > group) && OVERLAP(*hole, *box))
            return 1;
    }
    return 0;
}

void sketch_show(void)
{
    static unsigned char erased[SKETCH_GROUPS], changed[SKETCH_GROUPS];
    struct picture *p;
    struct box holes;           /* around everything erased */
    const struct box *box;
    int group, was = 0, is = 0, were, are, erasures = 0;

    for (group = 0; group < groups; group++) {
        were = shown->end[group] - was;
        are = coming->end[group] - is;
        changed[group] = were != are || !same(&shown->mark[was], &coming->mark[is], are);
        if (changed[group]) {
            draw(&shown->mark[was], were, 1);
            draw(&coming->mark[is], are, 0);
            if (were) {
                box = &shown->box[group];
                if (!erasures)
                    holes = *box;
                GROW(holes, box->left, box->top);
                GROW(holes, box->right, box->bottom);
                erased[erasures++] = group;
            }
        }
        was += were;
        is += are;
    }
    for (group = is = 0; erasures && group < groups; group++) {
        box = &coming->box[group];
        if (OVERLAP(holes, *box) && holed(group, changed[group], erased, erasures))
            draw(&coming->mark[is], coming->end[group] - is, 0);
        is = coming->end[group];
    }
    p = shown;
    shown = coming;
    coming = p;
    count = groups = 0;
}
