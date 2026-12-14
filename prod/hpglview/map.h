#ifndef MAP_H
#define MAP_H

#include "plot.h"

/* A scaled IW tracks P1/P2 until SC fixes its physical bounds. */
typedef struct {
    point_t p1, p2, scale, offset;
    int rotation, scaled, clip, tracking;
    double sc[7], window[4];
    point_t low, high;
} map_t;

void map_reset(map_t *m);
void map_point(const map_t *m, double x, double y, point_t *v);
void map_inverse(const map_t *m, const point_t *v, double *x, double *y);
const char *map_set(map_t *m, const char *cmd, double *a, int n,
                    double *x, double *y);
int map_clip(const map_t *m, point_t *v, int n);

#endif
