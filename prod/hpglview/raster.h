#ifndef RASTER_H
#define RASTER_H

#include "plot.h"

/* Vertices have already been clipped and projected to the viewport. */
void raster_draw(int *x, int *y, int n, const ink_t *ink);

#endif
