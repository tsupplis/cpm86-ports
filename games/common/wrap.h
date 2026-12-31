/* Lines in a space that wraps: what leaves the frame on one side enters on
 * the other. */
#ifndef WRAP_H
#define WRAP_H

void wrap_frame(int left, int top, int right, int bottom);  /* pixels, inclusive */
/* An end may lie outside the frame by less than the frame's size. */
void wrap_line(int x0, int y0, int x1, int y1, int color);

#endif
