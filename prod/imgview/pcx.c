/* Indexed PC Paintbrush files. Coordinates are inclusive, and bytes per
 * line counts one plane, including any padding at its right edge. */
#include <string.h>
#include <unistd.h>
#include "pcx.h"

static unsigned word(const byte_t *p)
{
    return p[0] | ((unsigned)p[1] << 8);
}

/* Encoded bytes are read in blocks past the stream's own buffer. Reset by
 * raster_seek, because only one image is open at a time. */
static byte_t block[1024];
static const byte_t *next, *end;

static int raster_seek(pcx_t *pcx)
{
    next = end = block;
    return lseek(fileno(pcx->file), 128L, 0) >= 0;
}

static int refill(pcx_t *pcx)
{
    int size = read(fileno(pcx->file), block, sizeof(block));

    next = block;
    end = block + (size > 0 ? size : 0);
    return next != end;
}

/* PCX encodes the complete row as one stream. Runs can span planes,
 * but cannot spill into the next row. A null destination skips expansion
 * while locating the palette of a 256-color file. */
static const char *decode(pcx_t *pcx, byte_t *packed)
{
    register const byte_t *from = next;
    register byte_t *to = packed;
    int left = pcx->stride * pcx->planes;
    int value, count;

    while (left) {
        if (from == end) {
            if (!refill(pcx)) return "Truncated PCX raster";
            from = next;
        }
        value = *from++;
        if (value < 0xc0) {
            if (to) *to++ = value;
            --left;
            continue;
        }
        count = value & 63;
        if (!count || count > left) return "Invalid PCX run length";
        if (from == end) {
            if (!refill(pcx)) return "Truncated PCX run";
            from = next;
        }
        value = *from++;
        if (to) {
            memset(to, value, count);
            to += count;
        }
        left -= count;
    }
    next = from;
    return NULL;
}

/* Merge the four bit planes into one index per pixel. The last byte of a
 * plane can set pixels past the visible width, up to a multiple of eight. */
static void expand(const pcx_t *pcx, const byte_t *packed, byte_t *pixels)
{
    register const byte_t *from;
    register byte_t *to;
    byte_t *group;
    int plane, bit, value;

    memset(pixels, 0, pcx->image.width);
    for (plane = 0; plane < 4; ++plane) {
        from = packed + plane * pcx->stride;
        bit = 1 << plane;
        for (group = pixels; group < pixels + pcx->image.width; group += 8) {
            to = group;
            for (value = *from++; value; value = (value << 1) & 255) {
                if (value & 128) *to |= bit;
                ++to;
            }
        }
    }
}

const char *pcx_row(pcx_t *pcx, byte_t *pixels)
{
    static byte_t packed[MAX_WIDTH];
    const char *error;

    /* The caller reserves space for the padded stride of a single plane. */
    if (pcx->planes == 1) return decode(pcx, pixels);
    error = decode(pcx, packed);
    if (!error) expand(pcx, packed, pixels);
    return error;
}

const char *pcx_open(pcx_t *pcx, FILE *file)
{
    byte_t h[128];
    image_t *image = &pcx->image;
    unsigned left, top, right, bottom, stride;
    int minimum;

    if (fread(h, 1, sizeof(h), file) != sizeof(h)) return "Truncated PCX header";
    if (h[0] != 10) return "Not a PCX image";
    if (h[2] != 1) return "Unsupported PCX encoding";
    if (h[3] == 1 && h[65] == 4) image->colors = 16;
    else if (h[3] == 8 && h[65] == 1) image->colors = 256;
    else return "Unsupported PCX format (need 16 or 256 colors)";

    left = word(h + 4);
    top = word(h + 6);
    right = word(h + 8);
    bottom = word(h + 10);
    if (right < left || bottom < top) return "Invalid PCX bounds";
    /* Test the differences before adding one on the 16-bit target. */
    if (right - left >= MAX_WIDTH || bottom - top >= 4096)
        return "PCX exceeds 4096 x 4096";
    image->bottom_up = 0;
    image->width = right - left + 1;
    image->height = bottom - top + 1;
    minimum = image->colors == 16 ? (image->width + 7) / 8 : image->width;
    stride = word(h + 66);
    if (stride < minimum || stride > (unsigned)(MAX_WIDTH / h[65]))
        return "Invalid PCX stride";
    pcx->stride = stride;
    pcx->planes = h[65];
    pcx->file = file;
    if (image->colors == 16) memcpy(image->rgb, h + 16, 48);
    if (!raster_seek(pcx)) return "Cannot seek PCX raster";
    return NULL;
}

/* The marker immediately follows the last row. CP/M rounds files to
 * records, so seeking 769 bytes back from physical EOF is unreliable. */
const char *pcx_palette(pcx_t *pcx)
{
    int size;

    if ((next == end && !refill(pcx)) || *next++ != 12) return "Missing PCX palette";
    size = end - next;
    if (size > 768) size = 768;
    memcpy(pcx->image.rgb, next, size);
    if (size < 768 &&
        read(fileno(pcx->file), (byte_t *)pcx->image.rgb + size, 768 - size) != 768 - size)
        return "Truncated PCX palette";
    return NULL;
}

const char *pcx_prescan(pcx_t *pcx, int (*cancel)(void))
{
    const char *error;
    int y;

    for (y = 0; y < pcx->image.height; ++y) {
        if (cancel && cancel()) return "Cancelled";
        error = decode(pcx, NULL);
        if (error) return error;
    }
    error = pcx_palette(pcx);
    if (error) return error;
    if (!raster_seek(pcx)) return "Cannot rewind PCX raster";
    return NULL;
}
