#ifndef BMP_H
#define BMP_H

#include <stdio.h>
#include "image.h"

/* The caller owns the stream and a MAX_WIDTH byte row buffer. Read rows
 * sequentially, even for bottom-up files. They bypass the stream buffer, so
 * after a successful open the caller may only close the stream. Padding is
 * never displayed. */
typedef struct {
    image_t image;
    FILE *file;
    int stride, entries;
} bmp_t;

const char *bmp_open(bmp_t *bmp, FILE *file);
const char *bmp_row(bmp_t *bmp, byte_t *pixels);

#endif
