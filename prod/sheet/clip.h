#ifndef CLIP_H
#define CLIP_H
/* Coordinates are inclusive and ordered. NULL means success. */
const char *clip_take(int top, int left, int bottom, int right, int cut);
/* Paste at the given top-left corner. Copy translates references by the
 * displacement from the source; cut preserves the formula text. The snapshot
 * remains available for another paste. The caller recalculates after changes. */
const char *clip_paste(int row, int col);
void clip_close(void);
#endif
