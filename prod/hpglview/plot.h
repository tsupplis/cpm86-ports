#ifndef PLOT_H
#define PLOT_H

#include <stdio.h>

typedef struct {
    double x, y;
} point_t;

typedef struct {
    double width;                 /* Plotter units, zero for a hairline. */
    int number, red, green, blue; /* Negative red selects the default pen. */
} ink_t;

/* Both passes consume clipped plotter coordinates. Vertices and ink are
 * borrowed only for the duration of a call. Two vertices form a stroke,
 * three or more describe a solid convex polygon. */
typedef struct {
    void (*emit)(const point_t *points, int count, const ink_t *ink);
    int (*cancel)(void);
    char skipped[3];
} plot_t;

const char *plot_read(FILE *file, plot_t *output);

#endif
