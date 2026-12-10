#ifndef CLIP_H
#define CLIP_H
/* Coordinates are inclusive and ordered. NULL means success. */
const char *clip_take(int top, int left, int bottom, int right, int cut);
const char *clip_paste(int row, int col);
void clip_close(void);
#endif
