#ifndef IMAGE_H
#define IMAGE_H

/* A decoded row contains one palette index per visible pixel. Keep the
 * stride and plane padding private to the file reader. */
#define MAX_WIDTH 4096

typedef unsigned char byte_t;

typedef struct {
    int width, height, colors;
    int bottom_up;  /* File order only. Display coordinates start at the top. */
    byte_t rgb[256][3];
} image_t;

#endif
