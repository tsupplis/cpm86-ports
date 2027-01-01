#include <string.h>
#include "rock.h"

/* Private bits of a cell. The state bits mean falling for a rock or gem,
 * the direction for a bug or moth, and the age for a blast. */
#define TOUCHED (CELL_STATE(0xff) ^ 0xff)   /* changed in this step: do not visit it again */
#define STATE(n) ((n) << 4)
#define STATE_OF(cell) (((cell) >> 4) & 3)
#define FALLING STATE(1)

#define GEM_POINTS 10
#define EXTRA_GEM_POINTS 15
#define BLAST_STEPS 3
#define SLIME_LIMIT 150     /* larger slime turns to rock */
#define SLIME_ODDS 31       /* mask: a cell grows once in 32 steps */

const int game_toward[4] = {-COLS, 1, COLS, -1};

static void put(struct game *g, int at, int value)
{
    if (!(g->cell[at] & TOUCHED))
        g->changed[g->changes++] = at;
    g->cell[at] = value | TOUCHED;
}

static void move(struct game *g, int from, int to, int value)
{
    put(g, from, SPACE);
    put(g, to, value);
}

static int is_space(struct game *g, int at)
{
    return KIND(g->cell[at]) == SPACE;
}

static unsigned next_random(struct game *g)
{
    g->random = (g->random * 25173u + 13849u) & 0xffffu;
    return g->random >> 8;
}

/* Replace the 3 x 3 cells around a victim. Only a moth leaves gems. */
static void explode(struct game *g, int center)
{
    int blast = KIND(g->cell[center]) == MOTH ? GEMBLAST : BLAST;
    int row, at;

    for (row = center - COLS; row <= center + COLS; row += COLS)
        for (at = row - 1; at <= row + 1; ++at)
            switch (KIND(g->cell[at])) {
            case STEEL: case CLOSED: case OPEN:
                break;
            case MINER:
                if (g->state == ESCAPED)    /* he stands in the exit, out of reach */
                    break;
                g->state = DEAD;
                /* fall through */
            default:
                put(g, at, blast);
            }
}

/* Rocks and gems fall, crush what they hit and roll off round supports. */
static void drop(struct game *g, int at, int cell)
{
    int kind = KIND(cell), below = at + COLS, support = g->cell[below];

    switch (KIND(support)) {
    case SPACE:
        move(g, at, below, kind | FALLING);
        return;
    case MINER: case BUG: case MOTH:
        if (cell & FALLING) {
            explode(g, below);
            return;
        }
        break;
    case ROCK: case GEM:
        if (support & FALLING)
            break;
        /* fall through */
    case WALL:
        if (is_space(g, at - 1) && is_space(g, below - 1)) {
            move(g, at, at - 1, kind | FALLING);
            return;
        }
        if (is_space(g, at + 1) && is_space(g, below + 1)) {
            move(g, at, at + 1, kind | FALLING);
            return;
        }
    }
    g->cell[at] = kind;
}

static void take_gem(struct game *g)
{
    g->points += g->gems < g->needed ? GEM_POINTS : EXTRA_GEM_POINTS;
    if (++g->gems == g->needed)
        put(g, g->exit, OPEN);
}

static void walk(struct game *g, enum command command)
{
    int from = g->miner, to = from + game_toward[command], beyond;

    switch (KIND(g->cell[to])) {
    case SPACE: case DIRT:
        break;
    case GEM:
        take_gem(g);
        break;
    case OPEN:
        g->state = ESCAPED;
        break;
    case ROCK:
        beyond = to + game_toward[command];
        if (command == UP || command == DOWN ||
            (g->cell[to] & FALLING) || !is_space(g, beyond))
            return;
        put(g, beyond, ROCK);
        break;
    default:
        return;
    }
    move(g, from, to, MINER);
    g->miner = to;
}

/* Bugs follow the wall on their left and moths the wall on their right.
 * turn is the step from the current direction to the preferred one. */
static void crawl(struct game *g, int at, int cell, int turn)
{
    int kind = KIND(cell), heading = STATE_OF(cell), i, beside;

    for (i = 0; i < 4; ++i) {
        beside = KIND(g->cell[at + game_toward[i]]);
        if (beside == MINER || beside == SLIME) {
            explode(g, at);
            return;
        }
    }
    i = (heading + turn) & 3;
    if (!is_space(g, at + game_toward[i]))
        i = heading;
    if (is_space(g, at + game_toward[i]))
        move(g, at, at + game_toward[i], kind | STATE(i));
    else
        g->cell[at] = kind | STATE((heading - turn) & 3);
}

static void ooze(struct game *g, int at)
{
    int i, beside, dice;

    ++g->slime;
    for (i = 0; i < 4 && !g->slime_grows; ++i) {
        beside = KIND(g->cell[at + game_toward[i]]);
        g->slime_grows = beside == SPACE || beside == DIRT;
    }
    dice = next_random(g);
    if (dice & SLIME_ODDS)
        return;
    at += game_toward[(dice >> 5) & 3];
    beside = KIND(g->cell[at]);
    if (beside == SPACE || beside == DIRT)
        put(g, at, SLIME);
}

/* Trapped slime becomes gems, and slime that grew too large becomes rock. */
static void settle_slime(struct game *g)
{
    int at, result;

    if (!g->slime || (g->slime_grows && g->slime < SLIME_LIMIT))
        return;
    result = g->slime_grows ? ROCK : GEM;
    for (at = 0; at < CELLS; ++at)
        if (KIND(g->cell[at]) == SLIME)
            put(g, at, result);
}

static void burn(struct game *g, int at, int cell)
{
    int age = STATE_OF(cell) + 1, kind = KIND(cell);

    if (age < BLAST_STEPS)
        g->cell[at] = kind | STATE(age);
    else
        put(g, at, kind == GEMBLAST ? GEM : SPACE);
}

static void visit(struct game *g, int at, int cell, enum command command)
{
    switch (KIND(cell)) {
    case ROCK: case GEM:
        drop(g, at, cell);
        break;
    case MINER:
        if (command != STAY)
            walk(g, command);
        break;
    case BUG:
        crawl(g, at, cell, -1);
        break;
    case MOTH:
        crawl(g, at, cell, 1);
        break;
    case SLIME:
        ooze(g, at);
        break;
    case BLAST: case GEMBLAST:
        burn(g, at, cell);
        break;
    }
}

void game_step(struct game *g, enum command command)
{
    register unsigned char *cell;
    unsigned char *end = g->cell + CELLS - COLS;
    int i;

    for (i = 0; i < g->changes; ++i)
        g->cell[g->changed[i]] &= ~TOUCHED;
    g->changes = g->slime = g->slime_grows = 0;

    if (g->state == PLAYING && --g->steps_left == 0)
        explode(g, g->miner);
    for (cell = g->cell + COLS; cell < end; ++cell)
        if (KIND(*cell) >= ROCK && !(*cell & TOUCHED))
            visit(g, (int)(cell - g->cell), *cell, command);
    settle_slime(g);
}

void game_place(struct game *g, int x, int y, enum kind kind)
{
    int at = y * COLS + x;

    g->cell[at] = kind;
    if (kind == MINER)
        g->miner = at;
    else if (kind == CLOSED)
        g->exit = at;
}

int game_seconds(const struct game *g)
{
    return (g->steps_left + STEPS_PER_SECOND - 1) / STEPS_PER_SECOND;
}

void game_seed(struct game *g, unsigned seed)
{
    g->random = seed;
}

void game_clear(struct game *g, int needed, int seconds)
{
    int x, y;

    memset(g, 0, sizeof(*g));
    g->needed = needed;
    g->steps_left = seconds * STEPS_PER_SECOND;
    for (x = 0; x < COLS; ++x)
        g->cell[x] = g->cell[CELLS - COLS + x] = STEEL;
    for (y = 0; y < ROWS; ++y)
        g->cell[y * COLS] = g->cell[y * COLS + COLS - 1] = STEEL;
}
