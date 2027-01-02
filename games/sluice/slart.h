/* The 24 x 24 pictures of the squares. */
#ifndef SLART_H
#define SLART_H

#include "sluice.h"

#define SIDE 24         /* pixels */

/* Build the pictures, in 16 colors or the four of CGA. */
void art_build(int cga);

/* Write row y of a square, SIDE pixels. stream: the STREAMS of the square, or
 * null for a dry one. */
void art_row(unsigned char *pixels, int kind, const struct stream *stream, int y);

#endif
