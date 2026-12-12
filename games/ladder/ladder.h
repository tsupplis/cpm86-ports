#ifndef LADDER_H
#define LADDER_H

#define COLS 79
#define ROWS 20
#define ROCKS 5

typedef struct {
    int x, y;
} point_t;

typedef struct {
    point_t pos;
    int dx, falling, delay;
} rock_t;

/* One tick accepts one direction (or KEEP) plus an optional jump. */
typedef enum {
    KEEP, LEFT, RIGHT, UP, DOWN, STOP, JUMP = 0x08
} action_t;

typedef enum {
    PLAYING, HIT, WON
} result_t;

/* The simulation owns every cell and actor. The display reads this state
 * after a tick. Coordinates start at the upper left of the playfield. */
typedef struct {
    char field[ROWS][COLS];
    point_t player, dispenser;
    rock_t rock[ROCKS];
    action_t travel;
    int jump, jump_dx, score, bonus;
    unsigned seed;
} game_t;

void game_start(game_t *game, unsigned seed);
result_t game_step(game_t *game, action_t action);
extern const char *easy_street[ROWS];

#endif
