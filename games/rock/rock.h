/* The rules of one cave. Nothing here draws, reads keys or measures time. */
#ifndef ROCK_H
#define ROCK_H

#define COLS 40
#define ROWS 22
#define CELLS (COLS * ROWS)
#define STEPS_PER_SECOND 6

/* Kinds from ROCK on act by themselves and are visited in every step. */
enum kind {
    SPACE, DIRT, WALL, STEEL, CLOSED, OPEN,
    ROCK, GEM, MINER, BUG, MOTH, SLIME, BLAST, GEMBLAST,
    KINDS
};

enum command { STAY = -1, UP, RIGHT, DOWN, LEFT };
enum state { PLAYING, DEAD, ESCAPED };

/* A cell holds its kind in the low four bits. The others belong to rock.c.
 * CELL_STATE is all of a cell that the following steps depend on. */
#define KIND(cell) ((cell) & 15)
#define CELL_STATE(cell) ((cell) & 0x7f)

extern const int game_toward[4];    /* from a cell to the next one, by command */

/* Callers read the first group of fields. Only rock.c writes any of them. */
struct game {
    unsigned char cell[CELLS];
    int changed[CELLS];     /* cells whose picture the last step replaced */
    int changes;
    int needed, gems;
    long points;
    enum state state;

    int miner, exit;        /* cell numbers */
    int steps_left;
    int slime;              /* slime cells met in the current step */
    int slime_grows;
    unsigned random;
};

/* Empty the cave and surround it with steel. */
void game_clear(struct game *g, int needed, int seconds);
void game_place(struct game *g, int x, int y, enum kind kind);
void game_seed(struct game *g, unsigned seed);  /* varies the slime */
int game_seconds(const struct game *g);           /* left */
void game_step(struct game *g, enum command command);

#endif
