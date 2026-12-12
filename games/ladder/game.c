#include <string.h>
#include "ladder.h"

/* Treat the map boundary as solid for both player and rocks. */
static char terrain(const game_t *g, int x, int y)
{
    if (x < 0 || x >= COLS || y < 0 || y >= ROWS)
        return '|';
    return g->field[y][x];
}

static int solid(char tile)
{
    return tile == '=' || tile == '|';
}

static int supported(const game_t *g, point_t p)
{
    char below = terrain(g, p.x, p.y + 1);
    return solid(below) || below == 'H' || terrain(g, p.x, p.y) == 'H';
}

static unsigned roll(game_t *g)
{
    /* Fixed-width sequence on both the 8086 and the host test build. */
    g->seed = (g->seed * 25173u + 13849u) & 0xffffu;
    return g->seed >> 8;
}

static void queue_rock(game_t *g, rock_t *r)
{
    r->pos = g->dispenser;
    r->dx = roll(g) & 1 ? 1 : -1;
    r->delay = 2 + roll(g) % 25;
    r->falling = 1;
}

void game_start(game_t *g, unsigned seed)
{
    int x, y, i;
    char tile;
    memset(g, 0, sizeof(*g));
    g->seed = seed;
    g->travel = STOP;
    g->bonus = 35;
    for (y = 0; y < ROWS; ++y) {
        memset(g->field[y], ' ', COLS);
        for (x = 0; easy_street[y][x]; ++x) {
            tile = easy_street[y][x];
            if (tile == 'p') {
                g->player.x = x;
                g->player.y = y;
            } else {
                g->field[y][x] = tile;
                if (tile == 'V') {
                    g->dispenser.x = x;
                    g->dispenser.y = y;
                }
            }
        }
    }
    for (i = 0; i < ROCKS; ++i)
        queue_rock(g, &g->rock[i]);
}

static void move_player(game_t *g, action_t action)
{
    /* The Pascal running jump rises twice, travels level for two steps,
     * then descends twice. A standing jump pauses once at its apex. */
    static const int running[] = {-1, -1, 0, 0, 1, 1};
    static const int standing[] = {-1, -1, 0, 1, 1};
    point_t p;
    int dx = 0, dy = 0;
    int jump_requested = action & JUMP, walking = 0;
    char here, below;

    p = g->player;
    here = terrain(g, p.x, p.y);
    below = terrain(g, p.x, p.y + 1);

    if (!g->jump) {
        action &= ~JUMP;
        if (action == LEFT || action == RIGHT || action == STOP)
            g->travel = action;
        else if (action == UP && here == 'H')
            g->travel = UP;
        else if (action == DOWN && (here == 'H' || below == 'H'))
            g->travel = DOWN;

        if (jump_requested && supported(g, p)) {
            g->jump_dx = (g->travel == RIGHT) - (g->travel == LEFT);
            g->jump = 1;
        }
    }
    if (g->jump) {
        dx = g->jump_dx;
        dy = dx ? running[g->jump - 1] : standing[g->jump - 1];
        if (++g->jump > (dx ? 6 : 5))
            g->jump = 0;
    } else if (!supported(g, p)) {
        dy = 1;
    } else if (g->travel == UP) {
        char above = terrain(g, p.x, p.y - 1);
        if (above == 'H' || above == '&' || above == '$')
            dy = -1;
        else
            g->travel = STOP;
    } else if (g->travel == DOWN) {
        if (here == 'H' || below == 'H')
            dy = 1;
        else
            g->travel = STOP;
    } else {
        dx = (g->travel == RIGHT) - (g->travel == LEFT);
        walking = dx != 0;
    }

    if (solid(terrain(g, p.x + dx, p.y + dy))) {
        g->jump = 0;
        g->travel = STOP;
    } else {
        g->player.x += dx;
        g->player.y += dy;
        /* Catch a ladder on arrival, including an opening in the floor.
         * A fresh horizontal command can walk off the rung on the next tick. */
        if (walking && (terrain(g, g->player.x, g->player.y) == 'H' ||
                        terrain(g, g->player.x, g->player.y + 1) == 'H'))
            g->travel = STOP;
        if (g->jump && terrain(g, g->player.x, g->player.y) == 'H') {
            g->jump = 0;
            g->travel = STOP;
        }
    }
}

static void move_rock(game_t *g, rock_t *r)
{
    char below;
    if (r->delay) {
        --r->delay;
        return;
    }
    below = terrain(g, r->pos.x, r->pos.y + 1);
    if (!solid(below) && (below != 'H' || r->falling || roll(g) % 3 == 0)) {
        ++r->pos.y;
        r->falling = 1;
    } else {
        r->falling = 0;
        if (solid(terrain(g, r->pos.x + r->dx, r->pos.y)))
            r->dx = -r->dx;
        if (!solid(terrain(g, r->pos.x + r->dx, r->pos.y)))
            r->pos.x += r->dx;
    }
    if (terrain(g, r->pos.x, r->pos.y) == '*')
        queue_rock(g, r);
}

static int same(point_t a, point_t b)
{
    return a.x == b.x && a.y == b.y;
}

result_t game_step(game_t *g, action_t action)
{
    point_t before, old;
    int i, airborne = g->jump || (action & JUMP);
    char *tile;
    before = g->player;
    move_player(g, action);
    tile = &g->field[g->player.y][g->player.x];
    if (*tile == '$') {
        g->score += g->bonus;
        return WON;
    }
    if (*tile == '&') {
        g->score += g->bonus;
        *tile = ' ';
    }
    for (i = 0; i < ROCKS; ++i) {
        rock_t *r = &g->rock[i];
        old = r->pos;
        move_rock(g, r);
        if (r->delay)
            continue;
        /* Catch actors swapping cells in the same tick. */
        if (same(g->player, r->pos) || (same(g->player, old) && same(before, r->pos)))
            return HIT;
        if (airborne && g->player.x == r->pos.x && before.x != old.x &&
            r->pos.y > g->player.y && r->pos.y <= g->player.y + 2)
            g->score += 2;
    }
    return PLAYING;
}
