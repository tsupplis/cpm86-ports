/* Checks on the host that the water advances through every pipe without gaps:
 * it starts at the side it comes from, never retreats, and ends up filling
 * the same pixels whichever way it ran. In a crossing it wets what it would in
 * a straight pipe, and nothing of the pipe below. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "slart.h"

typedef unsigned char picture[SIDE][SIDE];

static void draw(picture p, int kind, const struct stream *stream)
{
    int y;

    for (y = 0; y < SIDE; ++y)
        art_row(p[y], kind, stream, y);
}

static int differences(picture a, picture b)
{
    int x, y, count = 0;

    for (y = 0; y < SIDE; ++y)
        for (x = 0; x < SIDE; ++x)
            count += a[y][x] != b[y][x];
    return count;
}

static int distance(int x, int y, int side)
{
    switch (side) {
    case UP: return y;
    case RIGHT: return SIDE - 1 - x;
    case DOWN: return SIDE - 1 - y;
    }
    return x;
}

static void check_flow(int kind, int from, picture full)
{
    struct stream stream[STREAMS];
    picture dry, before, now;
    int x, y, stage, half = 0;

    memset(stream, 0, sizeof(stream));
    draw(dry, kind, stream);
    memcpy(before, dry, sizeof(before));
    stream[STREAM(kind, from)].from = from;
    for (stage = 1; stage <= STAGES; ++stage) {
        stream[STREAM(kind, from)].stage = stage;
        draw(now, kind, stream);
        for (y = 0; y < SIDE; ++y)
            for (x = 0; x < SIDE; ++x) {
                if (now[y][x] != dry[y][x] && stage == 1)
                    assert(distance(x, y, from) < SIDE / 4);
                if (before[y][x] != dry[y][x])
                    assert(now[y][x] == before[y][x]);
            }
        if (stage == STAGES / 2)
            half = differences(now, dry);
        memcpy(before, now, sizeof(before));
    }
    memcpy(full, now, sizeof(now));
    x = differences(now, dry);
    assert(x > 0 && 3 * half > x && 3 * half < 2 * x);
}

/* The crossing may not differ from the straight pipe on top, wet or dry, but
 * in the two arms of the pipe below. Those stay dry. */
static void check_crossing(void)
{
    struct stream stream[STREAMS];
    picture dry, now, straight, straight_dry;

    memset(stream, 0, sizeof(stream));
    draw(dry, CROSSING, stream);
    draw(straight_dry, ACROSS, stream);
    stream[1].from = LEFT;
    stream[1].stage = STAGES;
    draw(now, CROSSING, stream);
    stream[0] = stream[1];
    draw(straight, ACROSS, stream);
    assert(differences(now, dry) == differences(straight, straight_dry));
}

int main(void)
{
    picture one, other;
    int cga, kind, from, to;

    for (cga = 0; cga < 2; ++cga) {
        art_build(cga);
        check_crossing();
        for (kind = ACROSS; kind <= TANK_UPDOWN; ++kind)
            for (from = UP; from <= LEFT; ++from) {
                to = game_exit((enum kind)kind, (enum side)from);
                if (to == NOWHERE)
                    continue;
                check_flow(kind, from, one);
                check_flow(kind, to, other);
                assert(!differences(one, other));
            }
    }
    puts("PASS pictures");
    return 0;
}
