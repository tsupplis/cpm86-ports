#include <string.h>
#include "dice.h"
#include "sluice.h"

#define PIPE_POINTS 10
#define EXTRA_POINTS 20         /* for a pipe beyond the needed ones */
#define TANK_POINTS 50
#define CROSSING_POINTS 50      /* when both ways are flooded */
#define REPLACE_POINTS 10       /* lost */
#define SECOND_POINTS 5         /* for a second of waiting given up */
#define TANK_SLOWNESS 3

static unsigned char full_bag[BAG] = {
    ACROSS, ACROSS, ACROSS, UPDOWN, UPDOWN, UPDOWN, CROSSING, CROSSING,
    RIGHT_DOWN, RIGHT_DOWN, LEFT_DOWN, LEFT_DOWN,
    UP_RIGHT, UP_RIGHT, UP_LEFT, UP_LEFT
};

/* The way out, by kind and the side of the way in. Sources let nothing in. */
static signed char exits[KINDS][4] = {
    {NOWHERE, NOWHERE, NOWHERE, NOWHERE},
    {NOWHERE, LEFT, NOWHERE, RIGHT},
    {DOWN, NOWHERE, UP, NOWHERE},
    {DOWN, LEFT, UP, RIGHT},
    {NOWHERE, DOWN, RIGHT, NOWHERE},
    {NOWHERE, NOWHERE, LEFT, DOWN},
    {RIGHT, UP, NOWHERE, NOWHERE},
    {LEFT, NOWHERE, NOWHERE, UP},
    {NOWHERE, LEFT, NOWHERE, RIGHT},
    {DOWN, NOWHERE, UP, NOWHERE},
    {NOWHERE, NOWHERE, NOWHERE, NOWHERE},
    {NOWHERE, NOWHERE, NOWHERE, NOWHERE},
    {NOWHERE, NOWHERE, NOWHERE, NOWHERE},
    {NOWHERE, NOWHERE, NOWHERE, NOWHERE},
    {NOWHERE, NOWHERE, NOWHERE, NOWHERE},
    {NOWHERE, NOWHERE, NOWHERE, NOWHERE}
};

#define IS_SOURCE(kind) ((kind) >= SOURCE_UP && (kind) <= SOURCE_LEFT)
#define IS_TANK(kind) ((kind) == TANK_ACROSS || (kind) == TANK_UPDOWN)
#define IS_PIPE(kind) ((kind) >= ACROSS && (kind) <= UP_LEFT)

int game_exit(enum kind kind, enum side from)
{
    return exits[kind][from];
}

int game_beside(int at, enum side side)
{
    switch (side) {
    case UP: return at >= COLS ? at - COLS : NOWHERE;
    case RIGHT: return at % COLS < COLS - 1 ? at + 1 : NOWHERE;
    case DOWN: return at < SQUARES - COLS ? at + COLS : NOWHERE;
    case LEFT: return at % COLS ? at - 1 : NOWHERE;
    }
    return NOWHERE;
}

void game_clear(struct game *g, int needed, int seconds, int pace)
{
    memset(g, 0, sizeof(*g));
    g->needed = needed;
    g->delay = g->wait = seconds * TICKS_PER_SECOND;
    g->pace = pace;
}

void game_place(struct game *g, int at, enum kind kind)
{
    g->kind[at] = kind;
    if (IS_SOURCE(kind))
        g->source = at;
    g->drains += kind == DRAIN;
}

/* Every full bag is shuffled, so no pipe stays away for long. */
static int deal(struct game *g)
{
    int i, other, swap;

    if (!g->bagged) {
        memcpy(g->bag, full_bag, BAG);
        for (i = BAG - 1; i > 0; --i) {
            g->random = dice_next(g->random);
            other = g->random % (i + 1);
            swap = g->bag[i];
            g->bag[i] = g->bag[other];
            g->bag[other] = swap;
        }
        g->bagged = BAG;
    }
    return g->bag[--g->bagged];
}

void game_start(struct game *g, unsigned seed)
{
    int i;

    g->random = seed ? seed : 1;
    for (i = 0; i < QUEUE; ++i)
        g->queue[i] = deal(g);
}

static int is_wet(const struct game *g, int at)
{
    return g->stream[at][0].stage || g->stream[at][1].stage;
}

int game_lay(struct game *g, int at)
{
    int i, kind = g->kind[at];

    if (g->state != PLAYING || g->busy || is_wet(g, at) ||
        (kind != GROUND && !IS_PIPE(kind)))
        return 0;
    if (kind != GROUND) {
        g->busy = TICKS_PER_SECOND;
        g->points = g->points > REPLACE_POINTS ? g->points - REPLACE_POINTS : 0;
    }
    g->kind[at] = g->queue[0];
    for (i = 1; i < QUEUE; ++i)
        g->queue[i - 1] = g->queue[i];
    g->queue[QUEUE - 1] = deal(g);
    return 1;
}

void game_open(struct game *g)
{
    g->points += SECOND_POINTS * (g->wait / TICKS_PER_SECOND);
    g->wait = 0;
    g->pace = 1;
}

/* The first drop of water in a square. */
static int wet(struct game *g, int at, int from)
{
    struct stream *s = &g->stream[at][STREAM(g->kind[at], from)];

    s->from = from;
    s->stage = 1;
    g->at = at;
    g->side = from;
    g->timer = 0;
    return at;
}

static int stop(struct game *g, int drained)
{
    g->state = g->pipes >= g->needed && (drained || !g->drains) ? WON : SPILLED;
    return NOWHERE;
}

static void count_pipe(struct game *g)
{
    int kind = g->kind[g->at];

    ++g->pipes;
    g->points += g->pipes > g->needed ? EXTRA_POINTS : PIPE_POINTS;
    if (IS_TANK(kind))
        g->points += TANK_POINTS;
    if (kind == CROSSING && g->stream[g->at][0].stage && g->stream[g->at][1].stage)
        g->points += CROSSING_POINTS;
}

/* The water has filled its square and goes on to the next. */
static int leave(struct game *g)
{
    int kind = g->kind[g->at], side, next;

    if (IS_SOURCE(kind))
        side = kind - SOURCE_UP;
    else {
        side = game_exit(kind, g->side);
        count_pipe(g);
    }
    next = game_beside(g->at, side);
    if (next == NOWHERE)
        return stop(g, 0);
    kind = g->kind[next];
    side = OPPOSITE(side);
    if (kind == DRAIN)
        return stop(g, 1);
    if (game_exit(kind, side) == NOWHERE || g->stream[next][STREAM(kind, side)].stage)
        return stop(g, 0);
    return wet(g, next, side);
}

int game_tick(struct game *g)
{
    struct stream *front;
    int kind;

    if (g->state != PLAYING)
        return NOWHERE;
    if (g->busy)
        --g->busy;
    if (g->wait && --g->wait)
        return NOWHERE;
    if (!g->stream[g->source][0].stage)
        return wet(g, g->source, OPPOSITE(g->kind[g->source] - SOURCE_UP));
    kind = g->kind[g->at];
    if (++g->timer < (IS_TANK(kind) ? TANK_SLOWNESS * g->pace : g->pace))
        return NOWHERE;
    g->timer = 0;
    front = &g->stream[g->at][STREAM(kind, g->side)];
    if (front->stage == STAGES)
        return leave(g);
    ++front->stage;
    return g->at;
}
