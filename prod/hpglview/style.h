#ifndef STYLE_H
#define STYLE_H

#include "map.h"

typedef struct {
    int count;
    double gap[20];            /* Alternating marks and spaces, normalized. */
} pattern_t;

typedef struct {
    ink_t pens[256];
    pattern_t pattern[8];
    double length, phase;
    int type, absolute;
    int saved_type;            /* LT99 requires a return to the same point. */
    double saved_phase, saved_x, saved_y;
} style_t;

void style_reset(style_t *s);
void style_reset_phase(style_t *s);
const char *style_set(style_t *s, const char *cmd, double *a, int n,
                      double x, double y);
void solid(plot_t *out, const map_t *map, const ink_t *ink, point_t *v, int n);
void stroke(plot_t *out, const map_t *map, style_t *s, int pen, point_t *v);

#endif
