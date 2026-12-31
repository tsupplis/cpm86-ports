/* Uncompressed Windows bitmaps. Read the fields explicitly so the file
 * layout is independent of structure alignment and Aztec's 16-bit int. */
#include <unistd.h>
#include "bmp.h"

static unsigned word(const byte_t *p)
{
    return p[0] | ((unsigned)p[1] << 8);
}

static unsigned long dword(const byte_t *p)
{
    return word(p) | ((unsigned long)word(p + 2) << 16);
}

/* The file header counts bytes from the start of the file. The color
 * table immediately follows the DIB header, but the raster may not. */
const char *bmp_open(bmp_t *bmp, FILE *file)
{
    byte_t h[54], color[4];
    image_t *image = &bmp->image;
    unsigned long size, offset, dib, used;
    long width, height;
    int i, bits;

    if (fread(h, 1, sizeof(h), file) != sizeof(h)) return "Truncated BMP header";
    if (h[0] != 'B' || h[1] != 'M') return "Not a BMP image";
    size = dword(h + 2);
    offset = dword(h + 10);
    dib = dword(h + 14);
    if (dib != 40 && dib != 108 && dib != 124) return "Unsupported BMP header";
    bits = word(h + 28);
    if (word(h + 26) != 1 || (bits != 4 && bits != 8))
        return "Unsupported BMP format (need 4 or 8 bits)";
    if (dword(h + 30)) return "Unsupported BMP compression";

    /* Bound signed dimensions before negating height or narrowing to int. */
    width = (long)dword(h + 18);
    height = (long)dword(h + 22);
    if (width <= 0 || !height) return "Invalid BMP bounds";
    if (width > MAX_WIDTH || height < -4096L || height > 4096L)
        return "BMP exceeds 4096 x 4096";
    image->width = (int)width;
    image->bottom_up = height > 0;
    image->height = (int)(height > 0 ? height : -height);
    image->colors = 1 << bits;
    bmp->stride = bits == 4 ? (image->width + 1) / 2 : image->width;
    bmp->stride = (bmp->stride + 3) & ~3;

    /* A short palette limits valid indices without changing pixel depth.
     * Check the range by subtraction to avoid wrapping a large offset. */
    used = dword(h + 46);
    if (used > (unsigned long)image->colors) return "Invalid BMP palette";
    bmp->entries = used ? (int)used : image->colors;
    if (offset < 14 + dib + 4 * bmp->entries || offset > 0x7fffffffUL)
        return "Invalid BMP offset";
    if (size < offset || size - offset < (long)bmp->stride * image->height)
        return "Invalid BMP size";
    if (dib != 40 && fseek(file, (long)dib + 14, 0)) return "Cannot seek BMP palette";
    for (i = 0; i < bmp->entries; ++i) {
        if (fread(color, 1, 4, file) != 4) return "Truncated BMP palette";
        image->rgb[i][0] = color[2];
        image->rgb[i][1] = color[1];
        image->rgb[i][2] = color[0];
    }
    /* Duplicate a real color so unused slots cannot influence reduction. */
    for (; i < image->colors; ++i) {
        image->rgb[i][0] = image->rgb[0][0];
        image->rgb[i][1] = image->rgb[0][1];
        image->rgb[i][2] = image->rgb[0][2];
    }
    /* Rows bypass the stream, which has already read ahead of the raster. */
    if (lseek(fileno(file), (long)offset, 0) < 0) return "Cannot seek BMP raster";
    bmp->file = file;
    return NULL;
}

const char *bmp_row(bmp_t *bmp, byte_t *pixels)
{
    register byte_t *from, *to;
    int x, value;

    if (read(fileno(bmp->file), pixels, bmp->stride) != bmp->stride)
        return "Truncated BMP raster";
    if (bmp->image.colors == 16) {
        /* Expand backwards in place. The left pixel uses the high nibble.
         * An odd-width row leaves its unused low nibble past the last pixel. */
        from = pixels + (bmp->image.width + 1) / 2;
        to = from + (from - pixels);
        while (from > pixels) {
            value = *--from;
            *--to = value & 15;
            *--to = value >> 4;
        }
    }
    if (bmp->entries < bmp->image.colors)
        for (x = 0; x < bmp->image.width; ++x)
            if (pixels[x] >= bmp->entries) return "Invalid BMP color index";
    return NULL;
}
