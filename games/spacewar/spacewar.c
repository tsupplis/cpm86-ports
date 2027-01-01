#include "dice.h"
#include "part.h"
#include "spacewar.h"

#define FUEL 8192
#define TORPEDOES 32
#define JUMPS 8             /* through hyperspace */
#define SHIP_SIZE 1024      /* sizes set how large and long an explosion is */
#define TORPEDO_SIZE 16
#define TURN 652            /* per frame; the original turns 1024 of 102944 */
#define SPIN 5              /* gained per frame with SW_MOMENTUM; originally 8 of 102944 */
#define RELOAD 16           /* frames between torpedoes */
#define TORPEDO_LIFE 96
#define RESTART (2 * TORPEDO_LIFE)
#define HIDDEN_FRAMES 32
#define EMERGING_FRAMES 64
#define RECHARGE 128
#define LONG_BLAST 8        /* frames: in the star or after a failed return */
#define TORPEDO_BLAST 2
#define NEAR 3072L          /* two objects collide when both distances are below
                             * NEAR and their sum is below NEAR + NEAR / 2 */
#define GRAVITY_UNIT 11     /* gravity measures distances in 2^11 units */
#define CAPTURE 1           /* squared distance at which the star takes a ship */

static unsigned roll(struct game *g)
{
    return g->random = dice_next(g->random);
}

static long wrapped(long v)
{
    if (v >= SPACE_HALF)
        return v - 2 * SPACE_HALF;
    if (v < -SPACE_HALF)
        return v + 2 * SPACE_HALF;
    return v;
}

static void drift(struct object *o)
{
    o->x = wrapped(o->x + part_long(o->dx, 3));
    o->y = wrapped(o->y + part_long(o->dy, 3));
}

/* count: how many more frames the explosion shows after this one. */
static void explode(struct object *o, int count)
{
    o->kind = EXPLOSION;
    o->count = count;
}

static int root(int n)      /* n < 16384 */
{
    int r = 0, bit;

    for (bit = 64; bit; bit >>= 1)
        if ((r + bit) * (r + bit) <= n)
            r += bit;
    return r;
}

/* The acceleration towards the star. Returns nonzero if the star takes the
 * ship instead. */
static int pull(const struct game *g, const struct object *o, long *ax, long *ay)
{
    int x = (int)part_long(o->x, GRAVITY_UNIT), y = (int)part_long(o->y, GRAVITY_UNIT);
    int square = x * x + y * y;
    long product, divisor;

    *ax = *ay = 0;
    if (square <= CAPTURE)
        return 1;
    product = (long)root(square) * square;
    /* The PDP-1 holds the product in two words of 17 bits and a sign, and
     * shifts them as one: far from the star the upper half counts double. */
    divisor = ((product >> 17) << 18 | (product & 0x1ffffL))
        >> (g->switches & SW_LIGHT_STAR ? 2 : 4);
    if (divisor >> 18)
        return 0;
    if (divisor & 0x20000L)                     /* the sign of an 18-bit word */
        divisor = -(~divisor & 0x1ffffL);
    if (divisor) {
        *ax = -o->x / divisor;
        *ay = -o->y / divisor;
    }
    return 0;
}

static void burn(struct game *g, struct ship *s)
{
    int length = roll(g) >> 12;

    if (length == 0)
        length = 1;
    while (length-- && s->fuel && --s->fuel)
        s->flame++;
}

static void launch(struct game *g, const struct object *o, int sin, int cos)
{
    struct object *t;

    for (t = g->object + SHIPS; t < g->object + OBJECTS; t++)
        if (t->kind == NONE) {
            t->kind = TORPEDO;
            t->x = wrapped(o->x - 2 * part(sin, 3));
            t->y = wrapped(o->y + 2 * part(cos, 3));
            t->dx = o->dx - part(sin, 2);
            t->dy = o->dy + part(cos, 2);
            t->count = TORPEDO_LIFE;
            t->size = TORPEDO_SIZE;
            return;
        }
}

static void fly(struct game *g, struct object *o, struct ship *s, int controls)
{
    int push = ((controls & TURN_LEFT) != 0) - ((controls & TURN_RIGHT) != 0);
    int thrust = (controls & THRUST) && s->fuel;
    int sin, cos;
    long ax = 0, ay = 0;

    if (g->switches & SW_MOMENTUM) {
        s->spin += push * SPIN;
        s->angle += s->spin;
    } else
        s->angle += push * TURN;
    s->angle &= 0xffffu;
    sin = sine(s->angle);
    cos = cosine(s->angle);
    s->flame = 0;
    if (!(g->switches & SW_NO_STAR) && pull(g, o, &ax, &ay)) {
        o->dx = o->dy = 0;
        if (g->switches & SW_STAR_KILLS)
            explode(o, LONG_BLAST - 1);
        else
            o->x = o->y = SPACE_HALF - 1;
        return;
    }
    if (thrust) {
        ax -= part(sin, 11);
        ay += part(cos, 11);
    }
    o->dx += ax;
    o->dy += ay;
    drift(o);
    if (controls & THRUST)
        burn(g, s);
    if ((o->count == 0 || --o->count == 0) && (controls & FIRE) && s->torpedoes) {
        s->torpedoes--;
        launch(g, o, sin, cos);
        o->count = RELOAD;
    }
    if ((s->recharge == 0 || --s->recharge == 0) && s->jumps
        && (controls & HYPERSPACE) == HYPERSPACE) {
        o->kind = HIDDEN;
        o->count = HIDDEN_FRAMES;
    }
}

static int nine_bits(struct game *g)    /* -256 .. 255 */
{
    return (int)(roll(g) >> 7) - 256;
}

/* Out of hyperspace: anywhere, at any speed and heading. */
static void emerge(struct game *g, struct object *o, struct ship *s)
{
    o->x = wrapped(o->x + ((long)nine_bits(g) << 9));
    o->y = wrapped(o->y + ((long)nine_bits(g) << 9));
    o->dx = nine_bits(g) * 16;
    o->dy = nine_bits(g) * 16;
    s->angle = roll(g);
    s->spin = 0;
    o->kind = EMERGING;
    o->count = EMERGING_FRAMES;
}

static void arrive(struct game *g, struct object *o, struct ship *s)
{
    o->kind = SHIP;
    if (s->jumps)
        s->jumps--;
    s->recharge = RECHARGE;
    s->risk++;
    if ((int)(roll(g) & 7) < s->risk)
        explode(o, LONG_BLAST - 1);
}

static void act(struct game *g, int i, int controls)
{
    struct object *o = &g->object[i];
    struct ship *s = &g->ship[i];       /* only for a ship */

    switch (o->kind) {
    case SHIP:
        fly(g, o, s, i == 0 ? controls >> 4 & 15 : controls & 15);
        break;
    case TORPEDO:
        if (--o->count)
            drift(o);
        else
            explode(o, TORPEDO_BLAST - 1);
        break;
    case EXPLOSION:
        if (o->count == 0)
            o->kind = NONE;
        else {
            o->count--;
            drift(o);
        }
        break;
    case HIDDEN:
        if (--o->count == 0)
            emerge(g, o, s);
        break;
    case EMERGING:
        if (--o->count == 0)
            arrive(g, o, s);
        break;
    }
}

static int solid(const struct object *o)
{
    return o->kind == SHIP || o->kind == TORPEDO;
}

/* The shorter way: space has no edge, as the 18-bit difference of the
 * PDP-1 has none. */
static long distance(long a, long b)
{
    long d = wrapped(a - b);

    return d < 0 ? -d : d;
}

static int touch(const struct object *a, const struct object *b)
{
    long x = distance(a->x, b->x), y;

    if (x >= NEAR)
        return 0;
    y = distance(a->y, b->y);
    return y < NEAR && x + y < NEAR + NEAR / 2;
}

/* a meets everything after it. Larger objects explode for longer. */
static void collide(struct game *g, struct object *a)
{
    struct object *b;
    int frames;

    for (b = a + 1; b < g->object + OBJECTS; b++)
        if (solid(b) && touch(a, b)) {
            frames = ((a->size + b->size) >> 8) - 1;
            if (frames < 1)
                frames = 1;
            explode(a, frames);
            explode(b, frames);
        }
}

static void new_round(struct game *g)
{
    int i;
    struct object *o;
    struct ship *s;
    static const struct ship fresh = { 0, 0, FUEL, TORPEDOES, 0, JUMPS, 0, 0 };

    for (o = g->object; o < g->object + OBJECTS; o++)
        o->kind = NONE;
    for (i = 0; i < SHIPS; i++) {
        o = &g->object[i];
        s = &g->ship[i];
        *s = fresh;
        o->kind = SHIP;
        o->size = SHIP_SIZE;
        o->count = 0;
        o->dx = o->dy = 0;
        o->x = o->y = i == 0 ? SPACE_HALF / 2 : -SPACE_HALF / 2;
        s->angle = i == 0 ? 32768u : 0;
    }
    g->restart = RESTART;
}

void game_start(struct game *g, int switches, unsigned seed)
{
    g->score[0] = g->score[1] = 0;
    g->switches = switches;
    g->random = seed ? seed : 1;
    new_round(g);
}

/* The round is decided when a ship is gone or neither can shoot. Whoever
 * still flies when the delay is over scores. As in the listing, a ship in
 * hyperspace is not flying: it neither holds the round nor scores. */
static int round_over(struct game *g)
{
    int i, flying = 0, armed = 0;

    for (i = 0; i < SHIPS; i++) {
        flying += g->object[i].kind == SHIP;
        armed += g->ship[i].torpedoes != 0;
    }
    if (flying == SHIPS && armed) {
        g->restart = RESTART;
        return 0;
    }
    if (--g->restart)
        return 0;
    for (i = 0; i < SHIPS; i++)
        g->score[i] += g->object[i].kind == SHIP;
    new_round(g);
    return 1;
}

int game_step(struct game *g, int controls)
{
    int i;

    if (round_over(g))
        return 1;
    for (i = 0; i < OBJECTS; i++) {
        if (g->object[i].kind == NONE)
            continue;
        if (solid(&g->object[i]))
            collide(g, &g->object[i]);
        act(g, i, controls);
    }
    return 0;
}
