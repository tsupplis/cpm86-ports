#ifndef BEZIER_H
#define BEZIER_H

#include "plot.h"

/* Consume one cubic from the current point through three supplied points.
 * The application owns the pen and decides whether to draw or record. */
typedef void (*step_t)(void *pen, double x, double y);
void bezier(void *pen, step_t step, double x, double y, const double *a);

#endif
