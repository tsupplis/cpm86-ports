#include "sketch.h"

struct mark {
    int x0, y0, x1, y1;
    char ink;
};

struct picture {
    struct mark mark[SKETCH_LINES];
    int end[SKETCH_GROUPS];     /* one past the last mark of each group */
};

static struct picture pictures[2];
static struct picture *shown = &pictures[0], *coming = &pictures[1];
static int count, groups;       /* of the coming picture so far */
static void (*draw_line)(int x0, int y0, int x1, int y1, int ink);

void sketch_open(void (*line)(int x0, int y0, int x1, int y1, int ink))
{
    int group;

    draw_line = line;
    count = groups = 0;
    for (group = 0; group < SKETCH_GROUPS; group++)
        shown->end[group] = 0;
}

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
    if (groups < SKETCH_GROUPS)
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

void sketch_show(void)
{
    struct picture *p;
    int group, was = 0, is = 0, were, are;

    for (group = 0; group < groups; group++) {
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
    count = groups = 0;
}
