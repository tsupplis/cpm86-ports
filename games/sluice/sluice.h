/* The rules of one level. Nothing here draws, reads keys or measures time. */
#ifndef SLUICE_H
#define SLUICE_H

#define COLS 10
#define ROWS 7
#define SQUARES (COLS * ROWS)
#define QUEUE 5
#define BAG 16
#define STAGES 12               /* in which the water crosses a square */
#define TICKS_PER_SECOND 18
#define NOWHERE (-1)

enum side { UP, RIGHT, DOWN, LEFT };
#define OPPOSITE(side) ((side) ^ 2)

/* The bends are named after the two sides they join. */
enum kind {
    GROUND, ACROSS, UPDOWN, CROSSING,
    RIGHT_DOWN, LEFT_DOWN, UP_RIGHT, UP_LEFT,
    TANK_ACROSS, TANK_UPDOWN,
    SOURCE_UP, SOURCE_RIGHT, SOURCE_DOWN, SOURCE_LEFT,
    BOULDER, DRAIN,
    KINDS
};

/* Water in a square. A crossing holds two streams, all others only the first. */
struct stream {
    unsigned char from;         /* the side it came in by */
    unsigned char stage;        /* 0 dry, STAGES full */
};
#define STREAMS 2
#define STREAM(kind, side) ((kind) == CROSSING ? (side) & 1 : 0)

enum state { PLAYING, WON, SPILLED };

/* Callers read the first group of fields. Only sluice.c writes any of them. */
struct game {
    unsigned char kind[SQUARES];
    struct stream stream[SQUARES][STREAMS];
    unsigned char queue[QUEUE]; /* the next pipe first */
    int needed, pipes;          /* to be flooded, and flooded */
    int delay, wait;            /* ticks before the water, and how many are left */
    int busy;                   /* ticks until the next pipe can be laid */
    long points;
    enum state state;

    int source, drains;
    int pace;                   /* ticks for a stage */
    int at, side;               /* the square with the front, and where it came in */
    int timer;                  /* ticks the front has spent in its stage */
    unsigned char bag[BAG];
    int bagged;                 /* pipes left in the bag */
    unsigned random;
};

/* An empty board. pace: ticks the water takes for one of the STAGES. */
void game_clear(struct game *g, int needed, int seconds, int pace);
void game_place(struct game *g, int at, enum kind kind);
void game_start(struct game *g, unsigned seed);     /* fills the queue */
/* Lay the next pipe, in place of a dry one if there is one. Returns 0 if that
 * is not possible there or now. */
int game_lay(struct game *g, int at);
void game_open(struct game *g);     /* let the water come now, and run fast */
/* Returns the square whose water changed, or NOWHERE. */
int game_tick(struct game *g);

/* The square next to one, or NOWHERE beyond the edge. */
int game_beside(int at, enum side side);
/* The side by which water leaves that came in by `from`, or NOWHERE. */
int game_exit(enum kind kind, enum side from);

#endif
