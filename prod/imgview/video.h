#ifndef VIDEO_H
#define VIDEO_H

#include "image.h"

/* Plan once before opening. A true result means the display can take
 * original indices immediately and needs video_reveal after the rows. */
int video_plan(const image_t *image);
const char *video_reveal(const image_t *image);

/* One display session at a time. A successful open must be paired with
 * close, even on a decoder error. Submit each row in file
 * order with its top-relative y coordinate. */
const char *video_open(const image_t *image);
void video_row(int y, const byte_t *pixels);
int video_cancel(void);
void video_wait(void);
void video_close(void);

#endif
