/* Checks the level reader, and wins every shipped level on the host. For each
 * a way is planned for the water, then laid with the pipes that the queue
 * deals, one every three seconds: the ones the way has no use for are put aside.
 * It must win most games, so that the levels are not too hard for a person. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "sllevels.h"
#include "source.h"

#define LEVELS 12
#define GAMES 40
#define MOST 30                 /* games to be won in each level */
#define LAY_TICKS (3 * TICKS_PER_SECOND)
#define SPARE 4                 /* pipes planned beyond the needed ones */
#define TRIES 400
#define EFFORT 20000            /* squares visited in one try */

static const char *text;
static struct game g;
static char name[LEVEL_NAME];

static int text_next(void)
{
    return *text ? *text++ : -1;
}

static enum level_result read_text(const char *from)
{
    text = from;
    levels_from(text_next);
    return level_read(&g, name);
}

static void expect_bad(const char *from, int line, const char *problem)
{
    int found;
    char *error;

    assert(read_text(from) == LEVEL_BAD);
    error = level_error(&found);
    if (found != line || strcmp(error, problem)) {
        printf("FAIL line %d: %s, expected line %d: %s\n", found, error, line, problem);
        assert(0);
    }
}

#define R "..........\n"
#define SIX R R R R R R

static void test_reader(void)
{
    assert(read_text("") == LEVEL_END);
    assert(read_text("; only\n\n; notes\n") == LEVEL_END);
    assert(read_text("; note\r\n\r\nlevel 7 20 5  A name of 21 letters\r\n"
                     ".#X=H^....\r\n" SIX "\nlevel 1 2 3\n.>........\n" R R R R R
                     "..........\x1a garbage") == LEVEL_READ);
    assert(!strcmp(name, "A name of 21 l"));
    assert(g.needed == 7 && g.wait == 20 * TICKS_PER_SECOND && g.pace == 5);
    assert(g.kind[0] == GROUND && g.kind[1] == BOULDER && g.kind[2] == DRAIN);
    assert(g.kind[3] == TANK_ACROSS && g.kind[4] == TANK_UPDOWN);
    assert(g.kind[5] == SOURCE_UP && g.source == 5 && g.drains == 1);
    assert(level_read(&g, name) == LEVEL_READ);
    assert(!name[0] && g.kind[1] == SOURCE_RIGHT && !g.drains);
    assert(level_read(&g, name) == LEVEL_END);

    expect_bad("cave 1 2 3 x\n", 1, "expected: level <pipes> <seconds> <pace> <name>");
    expect_bad("\nlevel 0 2 3 x\n", 2, "the pipes must be from 1 to 99");
    expect_bad("level 1 100 3 x\n", 1, "the seconds must be from 1 to 99");
    expect_bad("level 1 2 x\n", 1, "the pace must be from 1 to 9");
    expect_bad("level 1 2 3x\n", 1, "the pace must be from 1 to 9");
    expect_bad("level 1 2 99999999999 x\n", 1, "the pace must be from 1 to 9");
    expect_bad("level 1 2 3 x\n" R "....\n", 3, "a row needs 10 squares");
    expect_bad("level 1 2 3 x\n" R, 3, "a row needs 10 squares");
    expect_bad("level 1 2 3 x\n" R "...........\n", 3, "the row is longer than 10 squares");
    expect_bad("level 1 2 3 x\n" R "..?.......\n", 3, "unknown symbol");
    expect_bad("level 1 2 3 x\n" SIX R, 8, "a level has one source and at most one drain");
    expect_bad("level 1 2 3 x\n" SIX ">XX.......\n", 8,
               "a level has one source and at most one drain");
}

/* A small random sequence for the planner. */
static unsigned chance(unsigned below)
{
    static unsigned long state = 1;

    state = (state * 1103515245UL + 12345UL) & 0x7fffffffUL;
    return (unsigned)(state >> 16) % below;
}

static int way[SQUARES], length, effort, wanted;
static char used[SQUARES];

static int pipe_between(int from, int to)
{
    int kind;

    for (kind = ACROSS; kind <= UP_LEFT; ++kind)
        if (kind != CROSSING && game_exit((enum kind)kind, (enum side)from) == to)
            return kind;
    return GROUND;
}

/* Lead the water on from square at, which it leaves by side to. Way numbers
 * the squares. The way never crosses itself. */
static int plan(int at, int to)
{
    int next = game_beside(at, (enum side)to), from = OPPOSITE(to), i, side, first;

    if (next == NOWHERE || used[next] || !--effort)
        return 0;
    if (g.kind[next] == DRAIN)
        return length >= wanted;
    if (g.kind[next] != GROUND && game_exit((enum kind)g.kind[next], (enum side)from) == NOWHERE)
        return 0;
    used[next] = 1;
    way[length++] = next;
    if (!g.drains && length >= wanted)
        return 1;
    first = (int)chance(4);
    for (i = 0; i < 4 && effort > 0; ++i) {
        side = (first + i) & 3;
        if (side == from || (g.kind[next] != GROUND && side != OPPOSITE(from)))
            continue;
        if (plan(next, side))
            return 1;
    }
    used[next] = 0;
    --length;
    return 0;
}

static int find_way(const struct game *level, int pipes)
{
    int tries;

    g = *level;
    for (tries = 0; tries < TRIES; ++tries) {
        memset(used, 0, sizeof(used));
        used[g.source] = 1;
        length = 0;
        effort = EFFORT;
        wanted = pipes;
        if (plan(g.source, g.kind[g.source] - SOURCE_UP))
            return 1;
    }
    return 0;
}

/* The side by which the way goes on from its square i. */
static int side_after(int i)
{
    int side, next;

    for (side = UP; side <= LEFT; ++side) {
        next = game_beside(way[i], (enum side)side);
        if (next != NOWHERE && (i + 1 < length ? next == way[i + 1] : g.kind[next] == DRAIN))
            return side;
    }
    return NOWHERE;
}

static int wants(int i, int kind)
{
    int from = OPPOSITE(i ? side_after(i - 1) : g.kind[g.source] - SOURCE_UP);
    int to = side_after(i);

    if (kind == CROSSING)
        return to == OPPOSITE(from);
    return to == NOWHERE ? game_exit((enum kind)kind, (enum side)from) != NOWHERE :
           kind == pipe_between(from, to);
}

/* Where the next pipe is best laid: on the way, or out of it. */
static int choose(void)
{
    int i, at;

    for (i = 0; i < length; ++i)
        if (g.kind[way[i]] == GROUND && wants(i, g.queue[0]))
            return way[i];
    for (at = 0; at < SQUARES; ++at)
        if (!used[at] && g.kind[at] == GROUND)
            return at;
    for (at = 0; at < SQUARES; ++at)
        if (!used[at] && g.kind[at] >= ACROSS && g.kind[at] <= UP_LEFT)
            return at;
    return NOWHERE;
}

static int play(const struct game *level, unsigned seed)
{
    int i, at;

    g = *level;
    game_start(&g, seed);
    while (g.state == PLAYING) {
        for (i = 0; i < LAY_TICKS; ++i)
            game_tick(&g);
        at = choose();
        if (at != NOWHERE)
            game_lay(&g, at);
    }
    return g.state == WON;
}

static void test_levels(void)
{
    static struct game level;
    char title[LEVEL_NAME];
    int number, seed, won;

    assert(file_open("sluice.lvl"));
    levels_from(file_next);
    for (number = 1; level_read(&level, title) == LEVEL_READ; ++number) {
        assert(strlen(title) > 0);
        won = 0;
        for (seed = 1; seed <= GAMES; ++seed)
            won += (find_way(&level, level.needed + SPARE) ||
                    find_way(&level, level.needed)) && play(&level, 977u * seed);
        printf("level %2d %-14s won %d of %d\n", number, title, won, GAMES);
        assert(won >= MOST);
    }
    file_close();
    assert(number == LEVELS + 1);
}

int main(void)
{
    test_reader();
    test_levels();
    printf("PASS level reader and most games won in each of %d levels\n", LEVELS);
    return 0;
}
