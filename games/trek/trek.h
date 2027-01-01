/* What the game and its screens share: the sector map, the state a screen
 * shows and what the game needs from a screen. */
#ifndef TREK_H
#define TREK_H

#define SIDE 8          /* quadrants in the galaxy and sectors in a quadrant, each way */

/* What a sector holds. */
#define EMPTY   1
#define ENT     2
#define KLING   3
#define BASE    4
#define STAR    5

/* What is known of a quadrant, in one number. */
#define RECORD(klingons, bases, stars) ((klingons) * 100 + (bases) * 10 + (stars))
#define RECORD_KLINGONS(record) ((record) / 100)
#define RECORD_BASES(record) ((record) / 10 % 10)
#define RECORD_STARS(record) ((record) % 10)
#define UNKNOWN (-1)

enum condition { GREEN, YELLOW, RED, DOCKED, CONDITIONS };
extern char *trek_conditions[CONDITIONS];   /* their names */

struct scene {
    char sector[SIDE][SIDE];        /* by row and column */
    char *blind;                    /* null, or the report that the short range sensors are out */
    int record[SIDE][SIDE];
    int no_records;                 /* the galactic records are out */
    int quad_row, quad_col;         /* from 0 */
    int ent_row, ent_col;
    int years, stardate;
    int energy, energy_max;
    int torpedoes, klingons;
    enum condition condition;
    int over;                       /* the game has ended */
};

struct screen {
    /* Adds to the messages. A newline ends a line. */
    void (*say)(char *text);
    /* A line typed by the player; 0 if there is none. Unless blank_ok an
     * empty line is not taken. */
    int (*line)(char *prompt, char *line, int size, int blank_ok);
    int (*number)(char *prompt, double *value);     /* 0 if there is none */
    void (*scene)(const struct scene *s);   /* before each command and at the end */
    void (*records)(const struct scene *s); /* the player asks for the galactic records */
    void (*aim)(void);                      /* a torpedo leaves */
    void (*track)(int row, int col);        /* and passes this sector */
};

void trek_play(const struct screen *screen);    /* games until the player leaves */

#endif
