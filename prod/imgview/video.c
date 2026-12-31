/* All adapter, console and graphics calls live here. The decoders
 * supply original indices and never need to know the display mode. */
#include <stdio.h>
#include <string.h>
#include "conio.h"
#include "gfx.h"
#include "palette.h"
#include "video.h"

static palette_t palette;
static int mode, source_width;
static int column[640];
static byte_t row[640];
static int left, top, width, height, source_height, next_row, step;

/* Prefer the full source palette for indexed images and the larger
 * viewport for planar images. The library owns hardware discovery. */
int video_plan(const image_t *image)
{
    int caps = gfx_color_caps();

    if (caps & GFX_CAP_VGA)
        mode = image->colors == 256 ? MODE_VGA_320X200 : MODE_VGA_640X480;
    else
        mode = (caps & GFX_CAP_EGA_350) ? MODE_EGA_640X350 : 0;
    return mode == MODE_VGA_320X200;
}

/* EGA stores the high RGB bits in positions 2..0 and the low bits
 * in 5..3. Round each component to the nearest of four intensities. */
static int ega_color(const byte_t *rgb)
{
    int i, c, value = 0;
    for (i = 0; i < 3; ++i) {
        c = (rgb[i] + 42) / 85;
        value = (value << 1) | (c >> 1) | ((c & 1) << 3);
    }
    return value;
}

static int install(const image_t *image)
{
    int i;
    const byte_t *rgb;

    /* Keep mode 13h dark until every index and the trailer are valid. */
    if (mode == MODE_VGA_320X200) {
        for (i = 0; i < 256; ++i)
            if (gfx_dac_entry(i, 0, 0, 0)) return 0;
        return 1;
    }
    palette_build(&palette, image, 16);
    for (i = 0; i < palette.count; ++i) {
        rgb = image->rgb[palette.source[i]];
        if (mode == MODE_EGA_640X350) {
            if (gfx_palette_entry(i, ega_color(rgb))) return 0;
        } else {
            /* In planar VGA the attribute controller selects DAC slots. */
            if (gfx_palette_entry(i, i)) return 0;
            if (gfx_dac_entry(i, rgb[0] >> 2, rgb[1] >> 2, rgb[2] >> 2))
                return 0;
        }
    }
    return 1;
}

const char *video_open(const image_t *image)
{
    int sw, sh, x;

    if (!mode || gfx_mode(mode)) return "EGA or VGA graphics unavailable";
    if (!install(image)) {
        video_close();
        return "Cannot set display palette";
    }
    gfx_size(&sw, &sh);
    width = source_width = image->width;
    height = source_height = image->height;
    if (width > sw || height > sh) {
        if ((long)width * sh > (long)height * sw) {
            height = (long)height * sw / width;
            width = sw;
        } else {
            width = (long)width * sh / height;
            height = sh;
        }
        if (!width) width = 1;
        if (!height) height = 1;
    }
    left = (sw - width) / 2;
    top = (sh - height) / 2;
    for (x = 0; x < width; ++x)
        column[x] = (long)x * image->width / width;
    /* Walk the same sampling grid in either direction. Bottom-up files
     * need no reverse seeks, even when some source rows are skipped. */
    step = image->bottom_up ? -1 : 1;
    next_row = image->bottom_up ? height - 1 : 0;
    return NULL;
}

void video_row(int y, const byte_t *pixels)
{
    register const byte_t *from;
    register byte_t *to = row;
    byte_t *stop = row + width;
    int x;

    /* Downsampling never emits more than one line per source row. */
    if ((long)next_row * source_height / height != y) return;
    if (mode == MODE_VGA_320X200) {
        if (width == source_width) {
            gfx_scanline(left, top + next_row, pixels, width);
            next_row += step;
            return;
        }
        for (x = 0; x < width; ++x) row[x] = pixels[column[x]];
    } else if (width == source_width) {
        for (from = pixels; to < stop; ++from) *to++ = palette.slot[*from];
    } else {
        for (x = 0; x < width; ++x) row[x] = palette.slot[pixels[column[x]]];
    }
    gfx_scanline(left, top + next_row, row, width);
    next_row += step;
}

const char *video_reveal(const image_t *image)
{
    const byte_t *rgb;
    int i, right = left + width;

    /* With untranslated indices the darkest color need not be zero.
     * Paint only the margins before enabling the final DAC values. */
    if (width < 320 || height < 200) {
        palette_build(&palette, image, 256);
        memset(row, palette.source[0], 320);
        for (i = 0; i < 200; ++i) {
            if (i < top || i >= top + height)
                gfx_scanline(0, i, row, 320);
            else {
                if (left) gfx_scanline(0, i, row, left);
                if (right < 320) gfx_scanline(right, i, row, 320 - right);
            }
        }
    }
    for (i = 0; i < 256; ++i) {
        rgb = image->rgb[i];
        if (gfx_dac_entry(i, rgb[0] >> 2, rgb[1] >> 2, rgb[2] >> 2))
            return "Cannot set display palette";
    }
    return NULL;
}

static int exit_key(int c)
{
    return c == 27 || c == 'q' || c == 'Q' || c == 3;
}

int video_cancel(void)
{
    return kbhit() && exit_key(getch());
}

void video_wait(void)
{
    /* Once the complete image is visible, any console key dismisses it. */
    getch();
}

void video_close(void)
{
    gfx_mode(MODE_TEXT);
}
