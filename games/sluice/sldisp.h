/* What the game needs from a screen: 24 rows of 40 cells, of 8 x 8 pixels or
 * two characters. A square of the board takes 3 x 3 cells. */
#ifndef SLDISP_H
#define SLDISP_H

#include "sluice.h"

#define SQUARE_CELLS 3
#define TEXT_COLS 40

/* In cells. */
#define STATUS_ROW 0
#define BOARD_COL 8
#define BOARD_ROW 1
#define QUEUE_COL 2
#define NEXT_ROW 19             /* the next pipe; the others wait above it */
#define WAITING_ROW 13
#define LABEL_ROW 17
#define GAUGE_ROW 22
#define MESSAGE_ROW 23
/* The top row of pipe i in the queue. */
#define QUEUE_ROW(i) ((i) ? WAITING_ROW - (SQUARE_CELLS + 1) * ((i) - 1) : NEXT_ROW)

enum tone { DIM, BRIGHT, ACCENT };
enum mark { PLAIN, CURSOR, BUSY };      /* busy: nothing can be laid yet */

struct display {
    int (*open)(int reduced);   /* 0 if unavailable; reduced: fewer colors */
    /* All but the status and the message, without a cursor. */
    void (*level)(const struct game *g);
    void (*square)(const struct game *g, int at, enum mark mark);
    /* The same after the water in the square moved by one stage. */
    void (*water)(const struct game *g, int at, enum mark mark);
    void (*queue)(const struct game *g);
    void (*gauge)(const struct game *g);    /* the time before the water */
    /* col: cells of one character, 0 to TEXT_COLS - 1 */
    void (*text)(int col, int row, char *text, enum tone tone);
    void (*close)(void);        /* leaves an empty text screen */
};

#endif
