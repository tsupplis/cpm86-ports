/* IMGVIEW [drive:]image.pcx|image.bmp
 * Keep the file and display lifetimes here so every decode failure
 * returns to the text console before reporting its diagnostic. */
#include <stdio.h>
#include "bmp.h"
#include "pcx.h"
#include "video.h"

/* Only one decoder is active. Share its palette storage and row buffer. */
static union {
    bmp_t bmp;
    pcx_t pcx;
} reader;
static byte_t pixels[MAX_WIDTH];

static const char *show(FILE *file)
{
    const char *error;
    const image_t *image;
    int first, bitmap, deferred, row, y;

    /* CP/M filenames are case independent. Dispatch on the file signature
     * so renamed images work without parsing the drive or extension. */
    first = getc(file);
    if (first == EOF) return "Empty image";
    if (ungetc(first, file) == EOF) return "Cannot read image";
    bitmap = first == 'B';
    if (bitmap) {
        error = bmp_open(&reader.bmp, file);
        image = &reader.bmp.image;
    } else {
        error = pcx_open(&reader.pcx, file);
        image = &reader.pcx.image;
    }
    if (error) return error;

    /* Only indexed PCX puts its palette after the raster. VGA can defer
     * palette installation, while EGA needs it to reduce the colors. */
    deferred = video_plan(image);
    if (!bitmap && !deferred && image->colors == 256) {
        error = pcx_prescan(&reader.pcx, video_cancel);
        if (error) return error;
    }
    error = video_open(image);
    if (error) return error;
    for (row = 0; row < image->height; ++row) {
        if (video_cancel()) break;
        error = bitmap ? bmp_row(&reader.bmp, pixels) : pcx_row(&reader.pcx, pixels);
        if (error) break;
        y = image->bottom_up ? image->height - 1 - row : row;
        video_row(y, pixels);
    }
    if (row == image->height && deferred) {
        if (!bitmap) error = pcx_palette(&reader.pcx);
        if (!error) error = video_reveal(image);
    }
    if (row == image->height && !error) video_wait();
    video_close();
    return error;
}

int main(int argc, char **argv)
{
    FILE *file;
    const char *error;

    if (argc != 2) {
        puts("Usage: IMGVIEW [drive:]image.pcx|image.bmp");
        return 1;
    }
    /* Aztec reads raw bytes in "r" mode and rejects the "b" suffix. */
    file = fopen(argv[1], "r");
    if (!file) {
        printf("Cannot open %s\n", argv[1]);
        return 1;
    }
    error = show(file);
    fclose(file);
    if (error) printf("%s: %s\n", argv[1], error);
    return error ? 1 : 0;
}
