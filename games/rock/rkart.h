/* The 8 x 8 pictures of the cells. */
#ifndef RKART_H
#define RKART_H

#include "gfx.h"
#include "rock.h"

#define FRAMES 2

/* Build both frames of every kind, in 16 colors or the four of CGA. */
void art_build(gfx_tile_t tiles[KINDS][FRAMES], int cga);

#endif
