/* The rules of Spacewar! 3.1 (PDP-1, 24 Sep 1962), one frame at a time.
 * Space is a square of 2^18 units that wraps; the star sits at 0, 0 and y
 * grows upwards. A full turn is 65536 angle units; at angle 0 a ship points
 * up and a growing angle turns it counter-clockwise. */
#ifndef SPACEWAR_H
#define SPACEWAR_H

#define OBJECTS 24              /* ships, torpedoes and explosions together */
#define SHIPS 2                 /* objects 0 and 1 */
#define SPACE_HALF 131072L

#define FRAMES_PER_SECOND 18    /* the pace the constants below assume */

/* The controls of one ship. Both turns together ask for hyperspace. */
#define TURN_LEFT 8
#define TURN_RIGHT 4
#define THRUST 2
#define FIRE 1
#define HYPERSPACE (TURN_LEFT | TURN_RIGHT)
#define CONTROLS(first, second) ((first) << 4 | (second))

/* The sense switches of the PDP-1 console. Switch 3 does nothing in 3.1 and
 * switch 4 only hides the background stars. */
#define SWITCH(n) (1 << ((n) - 1))
#define SW_MOMENTUM SWITCH(1)       /* a turn keeps going */
#define SW_LIGHT_STAR SWITCH(2)     /* a quarter of the gravity */
#define SW_NO_STARS SWITCH(4)
#define SW_STAR_KILLS SWITCH(5)     /* otherwise the star throws a ship to a corner */
#define SW_NO_STAR SWITCH(6)

#define FUEL 8192
#define TORPEDOES 32
#define JUMPS 8                     /* through hyperspace */
#define SHIP_SIZE 1024              /* sizes set how large and long an explosion is */
#define TORPEDO_SIZE 16

enum kind { NONE, SHIP, TORPEDO, EXPLOSION, HIDDEN, EMERGING };

struct object {
    char kind;
    long x, y;          /* -SPACE_HALF .. SPACE_HALF - 1 */
    long dx, dy;        /* eight times the units moved per frame */
    int count;          /* frames left: reload, life, explosion or hyperspace */
    int size;
};

struct ship {
    unsigned angle;
    int spin;           /* angle units per frame, kept with SW_MOMENTUM */
    int fuel;
    int torpedoes;
    int flame;          /* length of this frame's exhaust, 0 to 15 */
    int jumps;          /* left */
    int recharge;       /* frames until hyperspace works again */
    int risk;           /* eighths of the chance that the next return fails */
};

struct game {
    struct object object[OBJECTS];
    struct ship ship[SHIPS];
    int score[SHIPS];
    int switches;
    /* private to the rules */
    int restart;        /* frames until the round ends once it is decided */
    unsigned random;
};

void game_start(struct game *g, int switches, unsigned seed);   /* scores 0, first round */
/* One frame. controls: CONTROLS(first ship, second ship). Returns nonzero
 * when the round ended: the scores are updated and the next round is set up. */
int game_step(struct game *g, int controls);

int sine(unsigned angle);       /* -32767 .. 32767 */
#define cosine(angle) sine((angle) + 16384u)
int part(int v, int places);    /* v / 2^places, rounded towards zero as on the PDP-1 */

#endif
