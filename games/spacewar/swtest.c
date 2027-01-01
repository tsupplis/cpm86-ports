/* Host test of the rules. The expected numbers are worked out by hand from
 * the arithmetic of the Spacewar! 3.1 listing, not taken from the program. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "spacewar.h"

#define QUIET SW_NO_STAR
#define START 65536L            /* the first ship starts at START, START */

static struct game g;

static void steps(int count, int controls)
{
    while (count--)
        game_step(&g, controls);
}

static void test_sine(void)
{
    unsigned long a;                    /* the 8086 counts an unsigned to 65535 */
    double pi = acos(-1.0);

    for (a = 0; a < 65536ul; a += 64)
        assert(fabs(sine((unsigned)a) - 32767 * sin(a * pi / 32768)) <= 0.51);
    assert(sine(0) == 0 && sine(16384) == 32767 && sine(49152u) == -32767);
    assert(cosine(0) == 32767 && cosine(32768u) == -32767);
}

static void test_start(void)
{
    game_start(&g, 0, 1);
    assert(g.object[0].kind == SHIP && g.object[1].kind == SHIP);
    assert(g.object[0].x == START && g.object[0].y == START);
    assert(g.object[1].x == -START && g.object[1].y == -START);
    assert(g.ship[0].angle == 32768u && g.ship[1].angle == 0);
    assert(g.ship[0].fuel == 8192 && g.ship[1].torpedoes == 32);
    assert(g.object[2].kind == NONE);
}

/* Facing down, the first ship gains part(cos, 11) = -15 a frame and moves an
 * eighth of its speed, rounded towards zero. */
static void test_thrust(void)
{
    game_start(&g, QUIET, 1);
    steps(1, CONTROLS(THRUST, 0));
    assert(g.object[0].dy == -15 && g.object[0].dx == 0);
    assert(g.object[0].y == START - 1 && g.object[0].x == START);
    assert(g.ship[0].flame >= 1 && g.ship[0].flame <= 15);
    assert(g.ship[0].fuel == 8192 - g.ship[0].flame);
    assert(g.object[1].dy == 0 && g.ship[1].flame == 0);
    steps(1, 0);
    assert(g.object[0].dy == -15 && g.object[0].y == START - 2);
    assert(g.ship[0].flame == 0);
}

static void test_fuel_runs_out(void)
{
    long burnt = 0, speed;
    int i;

    game_start(&g, QUIET, 7);
    for (i = 0; i < 9000 && g.ship[0].fuel; i++) {
        steps(1, CONTROLS(THRUST, 0));
        burnt += g.ship[0].flame;
    }
    assert(g.ship[0].fuel == 0 && burnt == 8191);
    speed = g.object[0].dy;
    steps(5, CONTROLS(THRUST, 0));
    assert(g.object[0].dy == speed && g.ship[0].flame == 0);
}

/* At 32, 32 gravity units: 32^2 + 32^2 = 2048, root 45, product 92160.
 * Heavy star: 92160 >> 4 = 5760 and 65536 / 5760 = 11. Light: >> 2 gives 2. */
static void test_gravity(void)
{
    game_start(&g, 0, 1);
    steps(1, 0);
    assert(g.object[0].dx == -11 && g.object[0].dy == -11);
    assert(g.object[0].x == START - 1);
    assert(g.object[1].dx == 11 && g.object[1].x == -START + 1);
    game_start(&g, SW_LIGHT_STAR, 1);
    steps(1, 0);
    assert(g.object[0].dx == -2 && g.object[0].x == START);
}

/* At 58, 0: product 58 * 3364 = 195112 = 2^17 + 64040. The two-word shift
 * makes it 2^18 + 64040, so the divisor is 326184 >> 4 = 20386, not 12194. */
static void test_gravity_far(void)
{
    game_start(&g, 0, 1);
    g.object[0].x = 120000L;
    g.object[0].y = 0;
    steps(1, 0);
    assert(g.object[0].dx == -5 && g.object[0].dy == 0);
}

/* At 2, 0 the product is 8 and the divisor 0: no pull at all. */
static void test_gravity_gap(void)
{
    game_start(&g, 0, 1);
    g.object[0].x = 4096;
    g.object[0].y = 0;
    steps(1, 0);
    assert(g.object[0].dx == 0 && g.object[0].x == 4096);
}

static void test_star(void)
{
    int i;

    game_start(&g, 0, 1);
    g.object[0].x = 2048;
    g.object[0].y = 0;
    g.object[0].dx = 99;
    steps(1, 0);
    assert(g.object[0].kind == SHIP && g.object[0].dx == 0);
    assert(g.object[0].x == SPACE_HALF - 1 && g.object[0].y == SPACE_HALF - 1);

    game_start(&g, SW_STAR_KILLS, 1);
    g.object[0].x = 2048;
    g.object[0].y = 0;
    for (i = 0; i < 8; i++) {
        steps(1, 0);
        assert(g.object[0].kind == EXPLOSION);
    }
    steps(1, 0);
    assert(g.object[0].kind == NONE);
}

static void test_turn(void)
{
    game_start(&g, QUIET, 1);
    steps(1, CONTROLS(TURN_LEFT, TURN_RIGHT));
    assert(g.ship[0].angle == 32768u + 652 && g.ship[1].angle == 65536u - 652);
    steps(1, 0);
    assert(g.ship[0].angle == 32768u + 652);

    game_start(&g, QUIET | SW_MOMENTUM, 1);
    steps(2, CONTROLS(TURN_LEFT, 0));
    assert(g.ship[0].angle == 32768u + 5 + 10);
    steps(1, 0);
    assert(g.ship[0].angle == 32768u + 5 + 10 + 10);
}

/* Facing down: the torpedo starts 2 * (32767 >> 3) = 8190 below the ship at
 * 32767 >> 2 = 8191, and moves 8191 / 8 = 1023 in the same frame. */
static void test_torpedo(void)
{
    int i;

    game_start(&g, QUIET, 1);
    steps(1, CONTROLS(FIRE, 0));
    assert(g.object[2].kind == TORPEDO && g.ship[0].torpedoes == 31);
    assert(g.object[2].x == START && g.object[2].dy == -8191);
    assert(g.object[2].y == START - 8190 - 1023);
    for (i = 0; i < 15; i++) {
        steps(1, CONTROLS(FIRE, 0));
        assert(g.object[3].kind == NONE);
    }
    steps(1, CONTROLS(FIRE, 0));
    assert(g.object[3].kind == TORPEDO && g.ship[0].torpedoes == 30);

    game_start(&g, QUIET, 1);
    steps(1, CONTROLS(FIRE, 0));
    steps(94, 0);
    assert(g.object[2].kind == TORPEDO);
    assert(g.object[2].y == START - 8190 - 95 * 1023L);
    steps(1, 0);
    assert(g.object[2].kind == EXPLOSION);
    steps(1, 0);
    assert(g.object[2].kind == EXPLOSION);
    steps(1, 0);
    assert(g.object[2].kind == NONE);
}

static void test_magazine(void)
{
    int i, fired = 0;

    game_start(&g, QUIET, 1);
    for (i = 0; i < 40 * 16; i++) {
        steps(1, CONTROLS(FIRE, 0));
        fired = 32 - g.ship[0].torpedoes;
    }
    assert(fired == 32);
}

static void place(long x, long y)
{
    game_start(&g, QUIET, 1);
    g.object[1].x = g.object[0].x + x;
    g.object[1].y = g.object[0].y + y;
}

static void test_collision(void)
{
    int i;

    place(3072L, 0L);
    steps(1, 0);
    assert(g.object[0].kind == SHIP);
    place(3071L, 1537L);
    steps(1, 0);
    assert(g.object[0].kind == SHIP);
    place(-3071L, 1536L);
    for (i = 0; i < 7; i++) {           /* two ships: 2048 >> 8, less one */
        steps(1, 0);
        assert(g.object[0].kind == EXPLOSION && g.object[1].kind == EXPLOSION);
    }
    steps(1, 0);
    assert(g.object[0].kind == NONE && g.object[1].kind == NONE);
}

/* Space has no edge: the ships are 2000 apart across the seam, and on the
 * seam itself in the corner where the star throws a ship. */
static void test_collision_wraps(void)
{
    game_start(&g, QUIET, 1);
    g.object[0].x = SPACE_HALF - 1000;
    g.object[1].x = -SPACE_HALF + 1000;
    g.object[1].y = g.object[0].y;
    steps(1, 0);
    assert(g.object[0].kind == EXPLOSION && g.object[1].kind == EXPLOSION);
    game_start(&g, QUIET, 1);
    g.object[0].x = g.object[0].y = SPACE_HALF - 1;
    g.object[1].x = g.object[1].y = -SPACE_HALF + 100;
    steps(1, 0);
    assert(g.object[0].kind == EXPLOSION && g.object[1].kind == EXPLOSION);
}

static void test_torpedo_hits(void)
{
    int i;

    game_start(&g, QUIET, 1);
    g.object[1].x = START;
    g.object[1].y = START - 40000L;
    steps(1, CONTROLS(FIRE, 0));
    for (i = 0; i < 96 && g.object[1].kind == SHIP; i++)
        steps(1, 0);
    assert(g.object[1].kind == EXPLOSION && g.object[2].kind == EXPLOSION);
    assert(g.object[0].kind == SHIP);
    steps(2, 0);                        /* ship and torpedo: 1040 >> 8, less one */
    assert(g.object[1].kind == EXPLOSION);
    steps(1, 0);
    assert(g.object[1].kind == NONE);
    for (i = 3; i < 192; i++)           /* 192 frames after the hit */
        assert(game_step(&g, 0) == (i == 191));
    assert(g.score[0] == 1 && g.score[1] == 0);
    assert(g.object[1].kind == SHIP && g.ship[0].torpedoes == 32);
}

static void test_draw_scores_both(void)
{
    int i;

    game_start(&g, QUIET, 1);
    g.ship[0].torpedoes = g.ship[1].torpedoes = 0;
    for (i = 0; i < 191; i++)
        assert(game_step(&g, 0) == 0);
    assert(game_step(&g, 0) == 1);
    assert(g.score[0] == 1 && g.score[1] == 1);
}

static void test_wrap(void)
{
    game_start(&g, QUIET, 1);
    g.object[0].x = SPACE_HALF - 10;
    g.object[0].dx = 800;
    steps(1, 0);
    assert(g.object[0].x == -SPACE_HALF + 90);
}

/* 32 frames unseen, 64 frames as a point, then back with odds that grow by
 * an eighth each time. */
static void test_hyperspace(void)
{
    int i, seed, failed = 0, jump;

    game_start(&g, QUIET, 3);
    steps(1, CONTROLS(HYPERSPACE, 0));
    assert(g.object[0].kind == HIDDEN);
    steps(31, 0);
    assert(g.object[0].kind == HIDDEN && g.object[0].x == START);
    steps(1, 0);
    assert(g.object[0].kind == EMERGING);
    steps(63, 0);
    assert(g.object[0].kind == EMERGING);
    steps(1, 0);
    assert(g.object[0].kind != EMERGING && g.ship[0].jumps == 7);

    for (seed = 1; seed <= 800; seed++) {
        game_start(&g, QUIET, seed * 77u);
        steps(1 + 96, CONTROLS(HYPERSPACE, 0));
        failed += g.object[0].kind == EXPLOSION;
        if (g.object[0].kind == SHIP) {     /* not again before the recharge */
            steps(126, CONTROLS(HYPERSPACE, 0));
            assert(g.object[0].kind != HIDDEN);
            steps(2, CONTROLS(HYPERSPACE, 0));  /* or it ran into the other ship */
            assert(g.object[0].kind != SHIP);
        }
    }
    assert(failed > 60 && failed < 140);    /* one in eight of 800 */

    for (seed = 1; seed <= 50; seed++) {    /* nobody returns eight times */
        game_start(&g, QUIET, seed);
        for (jump = 0; jump < 8 && g.object[0].kind != EXPLOSION; jump++) {
            for (i = 0; i < 400 && g.object[0].kind == SHIP; i++)
                steps(1, CONTROLS(HYPERSPACE, 0));
            steps(96, 0);
        }
        assert(g.object[0].kind == EXPLOSION);
    }
}

int main(void)
{
    test_sine();
    test_start();
    test_thrust();
    test_fuel_runs_out();
    test_gravity();
    test_gravity_far();
    test_gravity_gap();
    test_star();
    test_turn();
    test_torpedo();
    test_magazine();
    test_collision();
    test_collision_wraps();
    test_torpedo_hits();
    test_draw_scores_both();
    test_wrap();
    test_hyperspace();
    puts("PASS spacewar rules");
    return 0;
}
