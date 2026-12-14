#ifndef SCREEN_H
#define SCREEN_H

#include "plot.h"

/* The application owns the display between a successful screen_open
 * and screen_close. The test build links a recording display instead. */
int screen_open(int cga, int *width, int *height);
void screen_line(int x0, int y0, int x1, int y1, const ink_t *pen);
int screen_cancel(void);
void screen_wait(void);
void screen_close(void);

#endif
