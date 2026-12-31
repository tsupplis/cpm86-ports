#ifndef PCX_H
#define PCX_H

#include <stdio.h>
#include "image.h"

/* The caller owns the binary stream and supplies one MAX_WIDTH buffer.
 * After a successful open the caller may only close the stream. Open one
 * image at a time.
 * Read exactly image.height rows after a successful open. Operations
 * return NULL on success or a static diagnostic on malformed input. */
typedef struct {
    FILE *file;
    int stride, planes;
    image_t image;
} pcx_t;

const char *pcx_open(pcx_t *pcx, FILE *file);

/* For 256-color files choose one path: prescan and rewind before reading
 * the rows, or read the trailing palette once after the last row. */
const char *pcx_prescan(pcx_t *pcx, int (*cancel)(void));
const char *pcx_palette(pcx_t *pcx);
const char *pcx_row(pcx_t *pcx, byte_t *pixels);

#endif
