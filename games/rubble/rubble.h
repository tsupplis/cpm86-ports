/* The rules of Rubble, one frame at a time. A ship breaks up drifting
 * rocks. Space wraps: a position runs from 0 to 65535 both across and down,
 * and y grows downwards. Space is 4 wide and 3 high, so a length takes
 * fewer units across than down: ROW units down, ROW_ACROSS units across. */
#ifndef RUBBLE_H
#define RUBBLE_H

#define ROCKS 24
#define SHOTS 4
#define ROW 328                 /* a 200th of the height */
#define ROW_ACROSS 246          /* the same length across */
#define SHIP_NOSE 6             /* rows from the ship's position to its nose */

#define TURN_LEFT 8
#define TURN_RIGHT 4
#define THRUST 2
#define FIRE 1
#define JUMP 16                 /* to a random place */

enum size { LARGE, MEDIUM, SMALL, SIZES };
enum state { FLYING, WRECKED, OVER };

struct body {
    unsigned x, y;
    int dx, dy;                 /* units a frame */
};

struct rock {
    char live;
    char size;                  /* enum size */
    char shape;                 /* 0 .. ROCK_SHAPES - 1 */
    struct body at;
};
#define ROCK_SHAPES 3

struct shot {
    int life;                   /* frames left; 0: none */
    struct body at;
};

struct game {
    struct rock rock[ROCKS];
    struct shot shot[SHOTS];
    struct body ship;
    unsigned angle;             /* 65536 to the turn; 0 points up, growing turns left */
    char state;                 /* enum state */
    char burning;               /* the engine fired this frame */
    int lives, wave;
    long score;
    /* private to the rules */
    int wait;                   /* frames until the next ship */
    int calm;                   /* frames until the next wave once the field is empty */
    int reload, recharge;       /* frames until the gun and the jump work again */
    unsigned random;
};

extern const int rock_radius[SIZES];    /* rows */

void game_start(struct game *g, unsigned seed);
void game_step(struct game *g, int controls);

#endif
