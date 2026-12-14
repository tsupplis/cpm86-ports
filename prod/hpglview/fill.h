#ifndef FILL_H
#define FILL_H

#include "style.h"

/* A convex piece supplied in physical coordinates. The caller reserves
 * room for up to eight vertices for the existing soft-clip operation. */
typedef struct {
    int type, scaled;
    double spacing, angle;
} fill_t;

void fill_reset(fill_t *f);
const char *fill_set(fill_t *f, const map_t *m, double *a, int n);
void paint(plot_t *out, const map_t *m, style_t *style, const fill_t *f,
           int pen, point_t *v, int n);

#endif
