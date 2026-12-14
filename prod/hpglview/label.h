#ifndef LABEL_H
#define LABEL_H

#include "map.h"
#include "scan.h"

typedef struct {
    double width, height, run, rise;
    int relative_size, relative_dir, origin;
} label_t;

void label_reset(label_t *l);
const char *label_set(label_t *l, const char *cmd, const double *a, int n);
const char *label_draw(label_t *l, scan_t *s, const map_t *m, plot_t *out,
                       const ink_t *ink, double *x, double *y);

#endif
