#ifndef PALETTE_H
#define PALETTE_H

#include "image.h"

/* Hardware slots are independent of file indices. Slot zero supplies
 * the unpainted margins, so give it the darkest available color. */
typedef struct {
    int count;
    byte_t source[256];
    byte_t slot[256];
} palette_t;

void palette_build(palette_t *pal, const image_t *image, int limit);

#endif
