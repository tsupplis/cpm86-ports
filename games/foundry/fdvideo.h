#ifndef FDVIDEO_H
#define FDVIDEO_H

#include "foundry.h"

int video_open(int cga);
void video_cell(int x, int y, int value);
void video_status(struct piece *next, unsigned long score, unsigned long lines);
void video_close(void);

#endif
