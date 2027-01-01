/* Checks the sketch on the host, with a screen that writes down the lines
 * it is asked for: E for an erased line, D for a drawn one, then its first
 * point. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "sketch.h"

static char events[400];

static void line(int x0, int y0, int x1, int y1, int ink)
{
    (void)x1; (void)y1;
    sprintf(events + strlen(events), "%c%d,%d ", ink ? 'D' : 'E', x0, y0);
}

/* Three things: one that stays across the path of the second, the second
 * at the given height, and one far away. */
static void picture(int height, char *expected)
{
    sketch_line(5, 0, 5, 20, 1);
    sketch_group();
    sketch_line(0, height, 10, height, 2);
    sketch_group();
    sketch_line(100, 100, 110, 100, 3);
    sketch_group();
    events[0] = 0;
    sketch_show();
    if (strcmp(events, expected)) {
        printf("FAIL height %d: %s, expected %s\n", height, events, expected);
        assert(0);
    }
}

int main(void)
{
    sketch_open(line);
    picture(10, "D5,0 D0,10 D100,100 ");
    picture(10, "");                            /* nothing changed */
    /* The erased line crossed the first thing, which is drawn again. */
    picture(50, "E0,10 D0,50 D5,0 ");
    picture(60, "E0,50 D0,60 ");                /* it crossed nothing */
    /* Erased after the moving thing was drawn, so that one is drawn again. */
    sketch_line(5, 0, 5, 20, 1);
    sketch_group();
    sketch_line(0, 15, 10, 15, 2);
    sketch_group();
    sketch_group();
    events[0] = 0;
    sketch_show();
    assert(!strcmp(events, "E0,60 D0,15 E100,100 "));
    sketch_line(5, 1, 5, 20, 1);
    sketch_group();
    sketch_line(0, 15, 10, 15, 2);
    sketch_group();
    sketch_line(0, 18, 10, 18, 3);
    sketch_group();
    events[0] = 0;
    sketch_show();                              /* the first moves under the second */
    assert(!strcmp(events, "E5,0 D5,1 D0,18 D0,15 "));
    puts("PASS sketch");
    return 0;
}
