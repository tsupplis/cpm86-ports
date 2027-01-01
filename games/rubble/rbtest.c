/* Test of the rules, on the host and on the target. Expected values follow
 * from the constants of the design: sizes, points, lives and frame counts. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "rubble.h"

#define MIDDLE 32768u

static struct game g;

static int live_rocks(int size)
{
    int i, n = 0;

    for (i = 0; i < ROCKS; i++)
        n += g.rock[i].live && (size < 0 || g.rock[i].size == size);
    return n;
}

/* A game with one still rock, out of the way unless moved. */
static struct rock *alone(int size)
{
    int i;

    game_start(&g, 5);
    for (i = 1; i < ROCKS; i++)
        g.rock[i].live = 0;
    g.rock[0].size = size;
    g.rock[0].at.x = g.rock[0].at.y = 100;
    g.rock[0].at.dx = g.rock[0].at.dy = 0;
    return &g.rock[0];
}

static void steps(int count, int controls)
{
    while (count--)
        game_step(&g, controls);
}

static void test_start(void)
{
    game_start(&g, 1);
    assert(g.state == FLYING && g.lives == 3 && g.wave == 1 && g.score == 0);
    assert(g.ship.x == MIDDLE && g.ship.y == MIDDLE && g.angle == 0);
    assert(live_rocks(LARGE) == 3 && live_rocks(-1) == 3);
}

/* A shot leaves the nose, 6 rows up, at 6 rows a frame and lasts 14 frames. */
static void test_shot(void)
{
    int i;

    alone(SMALL);
    steps(1, FIRE);
    assert(g.shot[0].life == 13 && g.shot[0].at.x == MIDDLE);
    assert(abs((int)(MIDDLE - g.shot[0].at.y) - 12 * ROW) <= 4);
    for (i = 0; i < 4; i++) {           /* the gun reloads for 4 frames */
        steps(1, FIRE);
        assert(g.shot[1].life == 0);
    }
    steps(1, FIRE);
    assert(g.shot[1].life == 13);
    steps(9, 0);
    assert(g.shot[0].life == 0 && g.shot[1].life == 4);
}

static void test_four_shots(void)
{
    int i, flying = 0;

    alone(SMALL);
    steps(13, FIRE);                    /* frames 0, 5 and 10 fire */
    for (i = 0; i < SHOTS; i++)
        flying += g.shot[i].life != 0;
    assert(flying == 3);
}

/* One large rock is worth 20 + 2 * 50 + 4 * 100 in all. */
static void test_breaking(void)
{
    struct rock *r = alone(LARGE);
    int guard;

    r->at.x = MIDDLE;
    r->at.y = MIDDLE - 30u * ROW;
    steps(1, FIRE);
    steps(5, 0);
    assert(g.score == 20 && live_rocks(MEDIUM) == 2 && live_rocks(-1) == 2);
    assert(g.shot[0].life == 0);
    for (guard = 0; guard < 4000 && live_rocks(-1); guard++) {
        int i;

        for (i = 0; i < ROCKS; i++)     /* hold every piece in the line of fire */
            if (g.rock[i].live) {
                g.rock[i].at.x = MIDDLE;
                g.rock[i].at.y = MIDDLE - 30u * ROW;
                g.rock[i].at.dx = g.rock[i].at.dy = 0;
            }
        steps(1, FIRE);
    }
    assert(live_rocks(-1) == 0 && g.score == 520);
}

static void test_wreck_and_lives(void)
{
    struct rock *r = alone(SMALL);
    int i;

    r->at.x = MIDDLE;
    r->at.y = MIDDLE;
    steps(1, 0);
    assert(g.state == WRECKED && g.lives == 3 && g.score == 100);
    assert(live_rocks(-1) == 0);
    for (i = 0; i < 35; i++) {
        steps(1, 0);
        assert(g.state == WRECKED);
    }
    steps(1, 0);
    assert(g.state == FLYING && g.lives == 2);
    assert(g.ship.x == MIDDLE && g.ship.y == MIDDLE && g.ship.dx == 0);
}

/* A rock in the middle keeps the next ship waiting. */
static void test_waits_for_room(void)
{
    struct rock *r = alone(SMALL);

    r->at.x = MIDDLE;
    r->at.y = MIDDLE;
    steps(1, 0);
    r->live = 1;
    r->size = LARGE;
    r->at.x = MIDDLE + 20u * ROW_ACROSS;
    steps(60, 0);
    assert(g.state == WRECKED);
    r->at.x = 100;
    steps(1, 0);
    assert(g.state == FLYING && g.lives == 2);
}

static void test_game_over(void)
{
    int life;

    alone(SMALL);
    for (life = 3; life > 0; life--) {
        assert(g.state == FLYING && g.lives == life);
        g.rock[1].live = 1;
        g.rock[1].size = SMALL;
        g.rock[1].at = g.ship;
        g.rock[1].at.dx = g.rock[1].at.dy = 0;
        steps(1 + 36, 0);
    }
    assert(g.state == OVER && g.lives == 0 && g.score == 300);
    steps(10, FIRE | THRUST);
    assert(g.state == OVER && g.shot[0].life == 0);
}

/* A cleared field brings the next wave after 36 frames, one rock larger. */
static void test_waves(void)
{
    int i;

    alone(SMALL)->live = 0;
    for (i = 0; i < 35; i++) {
        steps(1, 0);
        assert(live_rocks(-1) == 0);
    }
    steps(1, 0);
    assert(g.wave == 2 && live_rocks(LARGE) == 4);
    for (i = 0; i < ROCKS; i++)
        g.rock[i].live = 0;
    g.wave = 9;
    steps(36, 0);
    assert(g.wave == 10 && live_rocks(LARGE) == 6);    /* never more than six */
}

static void test_flying(void)
{
    unsigned y;

    alone(SMALL);
    steps(1, TURN_LEFT);
    assert(g.angle == 1100);
    steps(2, TURN_RIGHT);
    assert(g.angle == 65536u - 1100);
    alone(SMALL);
    steps(1, THRUST);
    assert(g.burning && g.ship.dy < 0 && g.ship.dx == 0);
    steps(300, THRUST);                 /* no faster than 4 rows a frame */
    assert(g.ship.dy >= -4 * ROW && g.ship.dy < -3 * ROW);
    steps(1, 0);
    assert(!g.burning);
    steps(600, 0);                      /* drag stops the ship in the end */
    assert(abs(g.ship.dy) < ROW / 4);
    g.ship.y = 100;
    g.ship.dy = -300;
    y = g.ship.y;
    steps(1, 0);
    assert(g.ship.y > 60000u && y == 100);
}

static void test_jump_and_extra_life(void)
{
    struct rock *r = alone(SMALL);

    steps(1, JUMP);
    assert(g.ship.x != MIDDLE || g.ship.y != MIDDLE);
    g.score = 4950;
    r->at = g.ship;
    r->at.y -= 30u * ROW;
    g.angle = 0;
    steps(1, FIRE);
    steps(5, 0);
    assert(g.score == 5050 && g.lives == 4);
}

/* Space wraps: half of it is the farthest two things can be, and the two
 * sides of an edge are next to each other. */
static void test_distance_wraps(void)
{
    struct rock *r = alone(LARGE);

    r->at.x = 0;                        /* exactly half of space from the ship */
    r->at.y = MIDDLE;
    steps(1, 0);
    assert(g.state == FLYING && live_rocks(-1) == 1);
    g.ship.x = 65500u;
    r->at.x = 30;                       /* 66 units away, over the edge */
    steps(1, 0);
    assert(g.state == WRECKED);
}

/* The engine pushes as hard to the left as to the right. */
static void test_thrust_is_even(void)
{
    int left;

    alone(SMALL);
    g.angle = 200;
    steps(1, THRUST);
    left = g.ship.dx;
    alone(SMALL);
    g.angle = 65536ul - 200;
    steps(1, THRUST);
    assert(left < 0 && g.ship.dx == -left);
}

int main(void)
{
    test_start();
    test_shot();
    test_four_shots();
    test_breaking();
    test_wreck_and_lives();
    test_waits_for_room();
    test_game_over();
    test_waves();
    test_flying();
    test_jump_and_extra_life();
    test_distance_wraps();
    test_thrust_is_even();
    puts("PASS rubble rules");
    return 0;
}
