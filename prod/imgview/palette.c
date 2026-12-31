#include "palette.h"

#define FARTHEST 0x7fff

/* Six significant bits per channel fit VGA. Even the maximum squared
 * distance (3 * 63 * 63) fits a signed 16-bit int. */
static byte_t level[256][3];

/* Give slot to every color closer to target than to its nearest slot so
 * far. Return the color that is still farthest from its slot. */
static int assign(const byte_t *target, int slot, int count, int *nearest, byte_t *slots)
{
    register const byte_t *color = level[0];
    int red = target[0], green = target[1], blue = target[2];
    int i, d, sum, limit, farthest = 0, best = 0;

    for (i = 0; i < count; ++i, color += 3) {
        limit = nearest[i];
        d = color[0] - red;
        sum = d * d;
        if (sum < limit) {
            d = color[1] - green;
            sum += d * d;
            if (sum < limit) {
                d = color[2] - blue;
                sum += d * d;
                if (sum < limit) {
                    nearest[i] = limit = sum;
                    slots[i] = slot;
                }
            }
        }
        if (limit > farthest) {
            farthest = limit;
            best = i;
        }
    }
    return best;
}

static void forget(int *nearest, int count)
{
    while (count--) nearest[count] = FARTHEST;
}

void palette_build(palette_t *pal, const image_t *image, int limit)
{
    static const byte_t black[3] = {0, 0, 0};
    int nearest[256];
    int i, best = 0, slot;

    for (i = 0; i < image->colors; ++i)
        for (slot = 0; slot < 3; ++slot) level[i][slot] = image->rgb[i][slot] >> 2;
    forget(nearest, image->colors);
    assign(black, 0, image->colors, nearest, pal->slot);
    for (i = 0; i < image->colors; ++i) {
        if (nearest[i] < nearest[best]) best = i;
        pal->source[i] = pal->slot[i] = i;
    }
    if (image->colors <= limit) {
        pal->count = image->colors;
        pal->source[0] = pal->slot[0] = best;
        pal->source[best] = pal->slot[best] = 0;
        return;
    }

    /* EGA has only 16 slots. Pick the color farthest from the current
     * selection and update each index's closest slot. This depends only
     * on the palette, so it needs no frame buffer or pixel histogram. */
    forget(nearest, image->colors);
    for (slot = 0; slot < limit; ++slot) {
        pal->source[slot] = best;
        best = assign(level[best], slot, image->colors, nearest, pal->slot);
        if (!nearest[best]) break;
    }
    pal->count = slot < limit ? slot + 1 : limit;
}
