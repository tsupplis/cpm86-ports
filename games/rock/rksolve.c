/* Host tool: finds a way through every cave of a cave file, for rktest.c.
 * A beam search over the rules of rock.c, with the slime of game_clear.
 * Usage: rksolve file > rock.sol
 * Each output line is one cave: a character per step, a dot to stay. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rkcaves.h"
#include "rksource.h"

#define MOVES 5
#define FAR 200

struct node {
    struct game game;
    double value;
    int parent;
    char move;
};

struct link {
    int parent;
    char move;
};

static const char keys[MOVES] = {'.', 'w', 'd', 's', 'a'};
static const int toward[4] = {-COLS, 1, COLS, -1};
static unsigned long noise = 1;

static int find(const struct game *g, int kind)
{
    int at;

    for (at = 0; at < CELLS; ++at)
        if (KIND(g->cell[at]) == kind)
            return at;
    return -1;
}

static int passable(int kind)
{
    return kind == SPACE || kind == DIRT || kind == GEM || kind == OPEN ||
           kind == GEMBLAST;
}

/* Steps to the nearest target, through cells the miner can enter. */
static int distance(const struct game *g, int from, const char *target)
{
    static int queue[CELLS], steps[CELLS];
    int head = 0, tail = 0, at, next, i;

    memset(steps, -1, sizeof(steps));
    queue[tail++] = from;
    steps[from] = 0;
    while (head < tail) {
        at = queue[head++];
        if (target[at] && at != from)
            return steps[at];
        for (i = 0; i < 4; ++i) {
            next = at + toward[i];
            if (steps[next] < 0 && passable(KIND(g->cell[next]))) {
                steps[next] = steps[at] + 1;
                queue[tail++] = next;
            }
        }
    }
    return FAR;
}

/* When the cave is short of gems, the place under a rock above a moth is
 * where digging drops the rock on it. */
static void mark_traps(const struct game *g, char *target)
{
    int at, row, col, below;

    for (at = COLS; at < CELLS - 4 * COLS; ++at) {
        if (KIND(g->cell[at]) > DIRT || KIND(g->cell[at - COLS]) != ROCK)
            continue;
        for (row = 1; row <= 4; ++row)
            for (col = -2; col <= 2; ++col) {
                below = at + row * COLS + col;
                if (below < CELLS && KIND(g->cell[below]) == MOTH)
                    target[at] = 1;
            }
    }
}

/* Higher is closer to the exit. */
static double value(const struct game *g)
{
    static char target[CELLS];
    int at, kind, gems = 0, done = g->gems >= g->needed;
    int miner = find(g, MINER), reach;

    memset(target, 0, sizeof(target));
    for (at = 0; at < CELLS; ++at) {
        kind = KIND(g->cell[at]);
        if (kind == GEM || kind == GEMBLAST) {
            ++gems;
            target[at] = !done;
        }
        if (kind == OPEN)
            target[at] = 1;
    }
    if (!done && g->gems + gems < g->needed)
        mark_traps(g, target);
    reach = distance(g, miner, target);
    noise = noise * 1103515245UL + 12345UL;
    return 60.0 * (done ? g->needed : g->gems) +
           30.0 * (g->gems + gems < g->needed ? g->gems + gems : g->needed) -
           reach + (done ? 500 : 0) + ((noise >> 16) % 100) * 0.03;
}

static unsigned long hash(const struct game *g)
{
    unsigned long h = 2166136261UL;
    int at;

    for (at = 0; at < CELLS; ++at)
        h = ((h ^ (g->cell[at] & 0x7f)) * 16777619UL) & 0xffffffffUL;
    return h | 1;
}

/* Returns 0 if the hash was seen in this step. */
static int unseen(unsigned long *seen, unsigned long size, unsigned long h)
{
    unsigned long slot = h % size;

    while (seen[slot] && seen[slot] != h)
        slot = (slot + 1) % size;
    if (seen[slot])
        return 0;
    seen[slot] = h;
    return 1;
}

static const struct node *ranked;

static int by_value(const void *a, const void *b)
{
    double x = ranked[*(const int *)a].value, y = ranked[*(const int *)b].value;

    return x < y ? 1 : x > y ? -1 : 0;
}

static void print_way(struct link **history, int depth, int parent, int last)
{
    char *way = malloc(depth + 2);
    int step;

    way[depth] = keys[last];
    way[depth + 1] = 0;
    for (step = depth - 1; step >= 0; --step) {
        way[step] = history[step][parent].move;
        parent = history[step][parent].parent;
    }
    puts(way);
    free(way);
}

/* Returns 1 and prints the way if one is found with this beam width. */
static int solve(const struct game *start, int beam)
{
    int limit = game_seconds(start) * STEPS_PER_SECOND, wide = beam * MOVES;
    unsigned long size = (unsigned long)wide * 2 + 1;
    struct node *now = malloc(sizeof(*now) * beam);
    struct node *next = malloc(sizeof(*next) * wide);
    unsigned long *seen = malloc(sizeof(*seen) * size);
    int *order = malloc(sizeof(*order) * wide);
    struct link **history = calloc(limit, sizeof(*history));
    int depth, count = 1, made, i, move, target, found = 0;
    struct node *child;

    now[0].game = *start;
    for (depth = 0; depth < limit && count && !found; ++depth) {
        made = 0;
        memset(seen, 0, sizeof(*seen) * size);
        for (i = 0; i < count && !found; ++i)
            for (move = 0; move < MOVES && !found; ++move) {
                if (move) {
                    target = KIND(now[i].game.cell[find(&now[i].game, MINER) +
                                                   toward[move - 1]]);
                    if (target == WALL || target == STEEL || target == CLOSED)
                        continue;
                }
                child = &next[made];
                child->game = now[i].game;
                game_step(&child->game, (enum command)(move - 1));
                if (child->game.state == ESCAPED) {
                    print_way(history, depth, i, move);
                    found = 1;
                } else if (child->game.state == PLAYING &&
                           unseen(seen, size, hash(&child->game))) {
                    child->parent = i;
                    child->move = keys[move];
                    child->value = value(&child->game);
                    order[made] = made;
                    ++made;
                }
            }
        ranked = next;
        qsort(order, made, sizeof(*order), by_value);
        count = made < beam ? made : beam;
        history[depth] = malloc(sizeof(**history) * (count + 1));
        for (i = 0; i < count; ++i) {
            now[i] = next[order[i]];
            history[depth][i].parent = now[i].parent;
            history[depth][i].move = now[i].move;
        }
    }
    for (i = 0; i < limit; ++i)
        free(history[i]);
    free(history);
    free(order);
    free(seen);
    free(next);
    free(now);
    return found;
}

int main(int argc, char **argv)
{
    static const int beams[] = {600, 1500, 4000};
    static struct game game;
    char name[CAVE_NAME];
    enum cave_result result;
    int number = 0, i, line;

    if (argc != 2 || !file_open(argv[1])) {
        fputs("Usage: rksolve file > rock.sol\n", stderr);
        return 1;
    }
    caves_from(file_next);
    while ((result = cave_read(&game, name)) == CAVE_READ) {
        ++number;
        for (i = 0; i < 3 && !solve(&game, beams[i]); ++i)
            ;
        if (i == 3) {
            fprintf(stderr, "No way found through cave %d, %s\n", number, name);
            return 1;
        }
        fprintf(stderr, "cave %d solved\n", number);
    }
    if (result == CAVE_BAD)
        fprintf(stderr, "line %d: %s\n", (cave_error(&line), line),
                cave_error(&line));
    file_close();
    return result == CAVE_BAD;
}
