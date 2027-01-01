#include "dice.h"
#include "part.h"
#include "rubble.h"
#include "sine.h"

#define TURN 1100           /* angle units a frame: a full turn in 3.3 seconds */
#define TOP_SPEED 4         /* rows a frame */
#define DRAG 6              /* the ship loses 1/2^DRAG of its speed a frame */
#define SHOT_LIFE 14
#define RELOAD 4
#define RECHARGE 18
#define SHIP_RADIUS 3       /* rows */
#define WRECK_FRAMES 36
#define WAVE_FRAMES 36
#define LIVES 3
#define FIRST_WAVE 3        /* large rocks; one more each wave up to MOST_ROCKS */
#define MOST_ROCKS 6        /* so that all their pieces fit in ROCKS */
#define CLEAR 40            /* rows around the middle that must be empty for a new ship */
#define EXTRA_LIFE 5000L

const int rock_radius[SIZES] = { 14, 8, 4 };
static const int rock_points[SIZES] = { 20, 50, 100 };

static unsigned roll(struct game *g)
{
    return g->random = dice_next(g->random);
}

static void drift(struct body *b)
{
    b->x = (b->x + b->dx) & 0xffffu;
    b->y = (b->y + b->dy) & 0xffffu;
}

/* The shortest way between a and b around the wrapping space: 0 to 32768. */
static unsigned apart(unsigned a, unsigned b)
{
    unsigned d = (a - b) & 0xffffu;

    return d > 32768u ? (0u - d) & 0xffffu : d;
}

/* Within `rows` both ways: a box, which is close enough for rubble. */
static int within(const struct body *a, const struct body *b, int rows)
{
    return apart(a->x, b->x) < (unsigned)(rows * ROW_ACROSS)
        && apart(a->y, b->y) < (unsigned)(rows * ROW);
}

/* A speed of `rows` 256ths of a row a frame towards `angle`. The products
 * fit 32 bits for up to 16 rows a frame. */
static void head(struct body *b, unsigned angle, int rows)
{
    b->dx -= (int)part_long(part_long((long)sine(angle) * rows, 8) * ROW_ACROSS, 15);
    b->dy -= (int)part_long(part_long((long)cosine(angle) * rows, 8) * ROW, 15);
}

static struct rock *free_rock(struct game *g)
{
    struct rock *r;

    for (r = g->rock; r < g->rock + ROCKS; r++)
        if (!r->live)
            return r;
    return 0;
}

/* Smaller rocks are faster: 0.4 to 0.8 rows a frame for a large one. */
static void throw_rock(struct game *g, struct rock *r, int size, unsigned x, unsigned y)
{
    unsigned angle;

    r->live = 1;
    r->size = size;
    r->shape = roll(g) % ROCK_SHAPES;
    r->at.x = x;
    r->at.y = y;
    r->at.dx = r->at.dy = 0;
    angle = roll(g);
    head(&r->at, angle, (100 + roll(g) % 100) * (size + 1));
}

/* Rocks enter over an edge: far from a new ship, which starts in the middle. */
static void new_wave(struct game *g)
{
    int count = FIRST_WAVE + g->wave, i;
    struct rock *r;

    g->wave++;
    g->calm = WAVE_FRAMES;
    if (count > MOST_ROCKS)
        count = MOST_ROCKS;
    for (i = 0; i < count && (r = free_rock(g)) != 0; i++)
        if (i & 1)
            throw_rock(g, r, LARGE, roll(g), 0);
        else
            throw_rock(g, r, LARGE, 0, roll(g));
}

static void new_ship(struct game *g)
{
    g->ship.x = g->ship.y = 32768u;
    g->ship.dx = g->ship.dy = 0;
    g->angle = 0;
    g->state = FLYING;
    g->reload = g->recharge = 0;
}

void game_start(struct game *g, unsigned seed)
{
    struct rock *r;
    struct shot *s;

    for (r = g->rock; r < g->rock + ROCKS; r++)
        r->live = 0;
    for (s = g->shot; s < g->shot + SHOTS; s++)
        s->life = 0;
    g->random = seed ? seed : 1;
    g->lives = LIVES;
    g->wave = 0;
    g->score = 0;
    g->burning = 0;
    g->wait = 0;
    new_ship(g);
    new_wave(g);
}

static int limited(int v, int most)
{
    return v > most ? most : v < -most ? -most : v;
}

static void fire(struct game *g)
{
    struct shot *s;

    for (s = g->shot; s < g->shot + SHOTS; s++)
        if (!s->life) {
            s->life = SHOT_LIFE;
            s->at = g->ship;
            s->at.dx = s->at.dy = 0;
            head(&s->at, g->angle, SHIP_NOSE * 256);
            drift(&s->at);              /* from the nose */
            s->at.dx = g->ship.dx;
            s->at.dy = g->ship.dy;
            head(&s->at, g->angle, SHIP_NOSE * 256);
            g->reload = RELOAD;
            return;
        }
}

static void fly(struct game *g, int controls)
{
    if (controls & TURN_LEFT)
        g->angle += TURN;
    if (controls & TURN_RIGHT)
        g->angle -= TURN;
    g->angle &= 0xffffu;
    g->burning = (controls & THRUST) != 0;
    if (g->burning)
        head(&g->ship, g->angle, 64);
    g->ship.dx = limited(g->ship.dx - part(g->ship.dx, DRAG), TOP_SPEED * ROW_ACROSS);
    g->ship.dy = limited(g->ship.dy - part(g->ship.dy, DRAG), TOP_SPEED * ROW);
    drift(&g->ship);
    if (g->reload)
        g->reload--;
    else if (controls & FIRE)
        fire(g);
    if (g->recharge)
        g->recharge--;
    else if (controls & JUMP) {
        g->ship.x = roll(g);
        g->ship.y = roll(g);
        g->ship.dx = g->ship.dy = 0;
        g->recharge = RECHARGE;
    }
}

/* Two pieces of the next size fly apart, if there is room for them. */
static void break_rock(struct game *g, struct rock *r)
{
    struct rock *piece;
    int size = r->size, i;
    unsigned x = r->at.x, y = r->at.y;
    long before = g->score;

    g->score += rock_points[size];
    if (g->score / EXTRA_LIFE != before / EXTRA_LIFE)
        g->lives++;
    r->live = 0;
    if (size == SMALL)
        return;
    for (i = 0; i < 2 && (piece = free_rock(g)) != 0; i++)
        throw_rock(g, piece, size + 1, x, y);
}

static void wreck(struct game *g)
{
    g->state = WRECKED;
    g->burning = 0;
    g->wait = WRECK_FRAMES;
}

static void shots(struct game *g)
{
    struct shot *s;
    struct rock *r;

    for (s = g->shot; s < g->shot + SHOTS; s++) {
        if (!s->life)
            continue;
        drift(&s->at);
        s->life--;
        for (r = g->rock; r < g->rock + ROCKS; r++)
            if (r->live && within(&s->at, &r->at, rock_radius[(int)r->size])) {
                s->life = 0;
                break_rock(g, r);
                break;
            }
    }
}

static int rocks(struct game *g)
{
    struct rock *r;
    int live = 0;

    for (r = g->rock; r < g->rock + ROCKS; r++) {
        if (!r->live)
            continue;
        live++;
        drift(&r->at);
        if (g->state == FLYING
            && within(&g->ship, &r->at, rock_radius[(int)r->size] + SHIP_RADIUS)) {
            break_rock(g, r);
            wreck(g);
        }
    }
    return live;
}

static int middle_clear(const struct game *g)
{
    const struct rock *r;
    struct body middle;

    middle.x = middle.y = 32768u;
    for (r = g->rock; r < g->rock + ROCKS; r++)
        if (r->live && within(&middle, &r->at, CLEAR))
            return 0;
    return 1;
}

/* After a wreck: the next ship once the middle is clear, or the end. */
static void recover(struct game *g)
{
    if (g->wait && --g->wait)
        return;
    if (g->lives > 1 && !middle_clear(g))
        return;
    if (--g->lives)
        new_ship(g);
    else
        g->state = OVER;
}

void game_step(struct game *g, int controls)
{
    if (g->state == OVER)
        return;
    if (g->state == FLYING)
        fly(g, controls);
    else
        recover(g);
    shots(g);
    if (rocks(g))
        g->calm = WAVE_FRAMES;
    else if (--g->calm == 0)
        new_wave(g);
}
