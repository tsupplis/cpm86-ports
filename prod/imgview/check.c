/* Test-only display for the native CMD. Printing each visible index keeps
 * the oracle independent of the adapter mapping and row padding. */
#include <stdio.h>
#include "video.h"

static int width, bottom_up;

int video_plan(const image_t *image) { return image->colors == 256; }
const char *video_reveal(const image_t *image) { return NULL; }

const char *video_open(const image_t *image)
{
    width = image->width;
    bottom_up = image->bottom_up;
    printf("%d %d %d\n", width, image->height, image->colors);
    return NULL;
}

void video_row(int y, const byte_t *pixels)
{
    int x;
    if (bottom_up) printf("%d ", y);
    for (x = 0; x < width; ++x) printf("%02x", (unsigned)pixels[x]);
    putchar('\n');
}

void video_close(void) {}
int video_cancel(void) { return 0; }
void video_wait(void) {}
