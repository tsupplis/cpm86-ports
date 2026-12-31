/* What the game needs from a screen: 24 rows of 40 cells or characters. Row 0 holds the
 * status, rows 1 to 22 the cave and row 23 the message. */
#ifndef RKDISP_H
#define RKDISP_H

#include "rock.h"

#define STATUS_ROW 0
#define CAVE_ROW 1
#define MESSAGE_ROW 23

enum tone { DIM, BRIGHT, ACCENT };

struct display {
    int (*open)(int reduced);   /* 0 if unavailable; reduced: fewer colors */
    void (*cave)(const struct game *g);     /* every cell */
    void (*changes)(const struct game *g);  /* cells the last step changed */
    void (*text)(int col, int row, char *text, enum tone tone);
    void (*close)(void);        /* leaves an empty text screen */
};

extern const struct display graphics_display;   /* reduced: CGA */
extern const struct display text_display;       /* reduced: monochrome */

#endif
