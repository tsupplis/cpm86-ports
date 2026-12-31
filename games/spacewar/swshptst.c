/* Host test of the outlines. The expected points come from following the
 * original tables by hand: one side of each ship, steps back and out. */
#include <assert.h>
#include <stdio.h>
#include "swshape.h"

static int has(const struct shape *s, int back, int out, int joined)
{
    int k;

    for (k = 0; k < s->count; k++)
        if (s->back[k] == back && s->out[k] == out && s->joined[k] == joined)
            return 1;
    return 0;
}

int main(void)
{
    const struct shape *needle, *wedge;

    shapes_build();
    needle = shape_of(0);
    wedge = shape_of(1);
    /* A thin body one step wide, a fin three steps out over the last six. */
    assert(needle->tail == 30 && needle->count <= SHAPE_POINTS);
    assert(has(needle, 0, 0, 0) && has(needle, 22, 1, 1) && has(needle, 24, 3, 1));
    assert(has(needle, 30, 3, 1) && has(needle, 30, 2, 1));
    assert(has(needle, 22, 1, 0) && has(needle, 30, 1, 1) && has(needle, 30, 0, 1));
    /* A wide wing six steps out and two inner lines to the tail. */
    assert(wedge->tail == 24 && wedge->count <= SHAPE_POINTS);
    assert(has(wedge, 0, 0, 0) && has(wedge, 14, 3, 1) && has(wedge, 24, 6, 1));
    assert(has(wedge, 14, 3, 0) && has(wedge, 21, 2, 1) && has(wedge, 24, 5, 1));
    assert(has(wedge, 21, 2, 0) && has(wedge, 24, 1, 1) && has(wedge, 24, 0, 1));
    puts("PASS spacewar outlines");
    return 0;
}
