#ifndef SOK_TILES_H
#define SOK_TILES_H

/* Prepare one display's artwork; draw at a pixel origin. */
void sktiles_init(int cga);
void sktiles_draw(char symbol, int x, int y);

#endif
