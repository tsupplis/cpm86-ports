#ifndef POLYGON_H
#define POLYGON_H

#include "fill.h"

/* The buffer belongs to one interpreter pass. PM2 retains it for repeated
 * FP/EP calls. Record plotter coordinates before applying the window. */
void poly_reset(void);
int poly_active(void);
void poly_add(const map_t *m, double x, double y, int down);
const char *poly_mode(int mode, const map_t *m, double x, double y, int down);
const char *poly_draw(plot_t *out, const map_t *m, style_t *style,
                      const fill_t *fill, int pen, int method);

#endif
