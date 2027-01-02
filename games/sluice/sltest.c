/* Checks the rules, on the host and on the target. The expected results follow
 * from README.md, worked out by hand. */
#include <stdio.h>
#include <string.h>
#include "sluice.h"

#define AT(x, y) ((y) * COLS + (x))
#define PACE 2
#define SECONDS 3

static struct game g;
static int failures;

static void check(char *what, int found, int expected)
{
    if (found != expected) {
        printf("FAIL %s: %d, expected %d\n", what, found, expected);
        ++failures;
    }
}

static void ticks(int count)
{
    while (count--)
        game_tick(&g);
}

/* A source at the left of row 3 that runs to the right, and pipes after it. */
static void build(int needed, int pipes)
{
    int x;

    game_clear(&g, needed, SECONDS, PACE);
    game_place(&g, AT(0, 3), SOURCE_RIGHT);
    for (x = 1; x <= pipes; ++x)
        game_place(&g, AT(x, 3), ACROSS);
    game_start(&g, 7);
}

static void finish(void)
{
    int limit = 20000;

    while (g.state == PLAYING && limit--)
        game_tick(&g);
}

static void test_time(void)
{
    struct stream *s = &g.stream[AT(1, 3)][0];

    build(1, 1);
    ticks(SECONDS * TICKS_PER_SECOND - 1);
    check("dry before the delay", g.stream[AT(0, 3)][0].stage, 0);
    check("the first drop is reported", game_tick(&g), AT(0, 3));
    check("nothing changes within a stage", game_tick(&g), NOWHERE);
    check("a stage is reported", game_tick(&g), AT(0, 3));
    ticks(STAGES * PACE - 3);
    check("the pipe is dry while the source fills", s->stage, 0);
    check("the front moves on", game_tick(&g), AT(1, 3));
    check("first stage", s->stage, 1);
    check("came from the left", s->from, LEFT);
    ticks(STAGES * PACE - 1);
    check("full", s->stage, STAGES);
    check("still playing", g.state, PLAYING);
    game_tick(&g);
    check("won at the open end", g.state, WON);
    check("one pipe", g.pipes, 1);
    check("its points", (int)g.points, 10);
}

static void test_ends(void)
{
    build(3, 2);
    finish();
    check("too few pipes", g.state, SPILLED);
    check("both counted", g.pipes, 2);
    build(1, 9);
    finish();
    check("the edge", g.state, WON);
    check("ten for the first, twenty for eight more", (int)g.points, 170);
    build(1, 1);
    game_place(&g, AT(2, 3), BOULDER);
    finish();
    check("a boulder", g.pipes, 1);
    build(1, 1);
    game_place(&g, AT(2, 3), UPDOWN);
    finish();
    check("a pipe that does not connect", g.pipes, 1);
    build(1, 2);
    game_place(&g, AT(9, 6), DRAIN);
    finish();
    check("the drain was missed", g.state, SPILLED);
    build(2, 2);
    game_place(&g, AT(3, 3), DRAIN);
    finish();
    check("the drain", g.state, WON);
    build(3, 2);
    game_place(&g, AT(3, 3), DRAIN);
    finish();
    check("the drain too soon", g.state, SPILLED);
}

/* Around through the bends and back across the first crossing:
 *   . r 7
 * > - + J     the water goes right, up, left, down */
static void test_loop(void)
{
    build(5, 1);
    game_place(&g, AT(2, 3), CROSSING);
    game_place(&g, AT(3, 3), UP_LEFT);
    game_place(&g, AT(3, 2), LEFT_DOWN);
    game_place(&g, AT(2, 2), RIGHT_DOWN);
    finish();
    check("loop", g.state, WON);
    check("the crossing counts twice", g.pipes, 6);
    check("5 x 10 + 20 + 50", (int)g.points, 120);
    check("upright stream", g.stream[AT(2, 3)][0].from, UP);
    check("stream across", g.stream[AT(2, 3)][1].from, LEFT);
    /* The fourth bend, and a loop that closes on a full pipe. */
    build(1, 1);
    game_place(&g, AT(2, 3), LEFT_DOWN);
    game_place(&g, AT(2, 4), UP_LEFT);
    game_place(&g, AT(1, 4), UP_RIGHT);
    finish();
    check("stopped by a pipe across", g.pipes, 4);
}

static void test_tank(void)
{
    build(1, 0);
    game_place(&g, AT(1, 3), TANK_ACROSS);
    ticks(SECONDS * TICKS_PER_SECOND + STAGES * PACE);
    check("the tank begins", g.stream[AT(1, 3)][0].stage, 1);
    ticks(3 * STAGES * PACE - 1);
    check("the tank takes three times as long", g.state, PLAYING);
    game_tick(&g);
    check("the tank is full", g.state, WON);
    check("10 + 50", (int)g.points, 60);
}

static void test_lay(void)
{
    int next, second, i, kind, dealt[KINDS];

    build(1, 1);
    next = g.queue[0];
    second = g.queue[1];
    check("lay", game_lay(&g, AT(5, 5)), 1);
    check("the next pipe is laid", g.kind[AT(5, 5)], next);
    check("the queue moves up", g.queue[0], second);
    check("free at once", g.busy, 0);
    check("not on the source", game_lay(&g, AT(0, 3)), 0);
    game_place(&g, AT(7, 5), TANK_ACROSS);
    check("not on a tank", game_lay(&g, AT(7, 5)), 0);
    g.points = 25;
    check("replace", game_lay(&g, AT(5, 5)), 1);
    check("replaced", g.kind[AT(5, 5)], second);
    check("replacing costs 10", (int)g.points, 15);
    check("busy", game_lay(&g, AT(6, 5)), 0);
    ticks(TICKS_PER_SECOND - 1);
    check("busy for a second", game_lay(&g, AT(6, 5)), 0);
    game_tick(&g);
    check("free again", game_lay(&g, AT(6, 5)), 1);
    g.points = 5;
    game_lay(&g, AT(6, 5));
    check("points stay positive", (int)g.points, 0);
    ticks(SECONDS * TICKS_PER_SECOND + STAGES * PACE);
    check("not on a wet pipe", game_lay(&g, AT(1, 3)), 0);

    /* Sixteen pipes in a row are one bag. */
    build(1, 0);
    memset(dealt, 0, sizeof(dealt));
    for (i = 0; i < BAG; ++i) {
        ++dealt[g.queue[0]];
        game_lay(&g, AT(i % COLS, 5 + i / COLS));
    }
    for (kind = ACROSS; kind <= UP_LEFT; ++kind)
        check("the bag", dealt[kind], kind == ACROSS || kind == UPDOWN ? 3 : 2);
}

static void test_open(void)
{
    build(1, 1);
    ticks(1);                   /* 53 ticks left: two whole seconds */
    game_open(&g);
    check("5 points a second", (int)g.points, 10);
    check("the water comes now", game_tick(&g), AT(0, 3));
    ticks(2 * STAGES - 1);
    check("one tick a stage", g.stream[AT(1, 3)][0].stage, STAGES);
    game_open(&g);
    check("nothing more to gain", (int)g.points, 10);
}

/* Each pipe lets water in by exactly two sides, a crossing by four, and back
 * out the way it came. */
static void test_exits(void)
{
    int kind, from, to, open;

    for (kind = 0; kind < KINDS; ++kind) {
        open = 0;
        for (from = UP; from <= LEFT; ++from) {
            to = game_exit((enum kind)kind, (enum side)from);
            if (to == NOWHERE)
                continue;
            ++open;
            check("the way back", game_exit((enum kind)kind, (enum side)to), from);
        }
        check("open sides", open, kind == CROSSING ? 4 :
              kind >= ACROSS && kind <= TANK_UPDOWN ? 2 : 0);
    }
    check("up at the edge", game_beside(AT(4, 0), UP), NOWHERE);
    check("right at the edge", game_beside(AT(9, 2), RIGHT), NOWHERE);
    check("down at the edge", game_beside(AT(4, 6), DOWN), NOWHERE);
    check("left at the edge", game_beside(AT(0, 2), LEFT), NOWHERE);
    check("down", game_beside(AT(4, 2), DOWN), AT(4, 3));
}

int main(void)
{
    test_time();
    test_ends();
    test_loop();
    test_tank();
    test_lay();
    test_open();
    test_exits();
    puts(failures ? "FAIL rules" : "PASS rules");
    return failures != 0;
}
