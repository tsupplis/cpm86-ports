#include "palette.h"

/* Six significant bits per channel fit VGA. Even the maximum squared
 * distance (3 * 63 * 63) fits a signed 16-bit int. */
static int distance(const byte_t *a, const byte_t *b)
{
    int r = (a[0] >> 2) - (b[0] >> 2);
    int g = (a[1] >> 2) - (b[1] >> 2);
    int bdiff = (a[2] >> 2) - (b[2] >> 2);
    return r * r + g * g + bdiff * bdiff;
}

void palette_build(palette_t *pal, const image_t *image, int limit)
{
    static const byte_t black[3] = {0, 0, 0};
    int nearest[256];
    int i, best = 0, slot, d, farthest;

    for (i = 0; i < image->colors; ++i) {
        nearest[i] = distance(image->rgb[i], black);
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
    for (slot = 0; slot < limit; ++slot) {
        pal->source[slot] = best;
        farthest = 0;
        for (i = 0; i < image->colors; ++i) {
            d = distance(image->rgb[i], image->rgb[pal->source[slot]]);
            if (!slot || d < nearest[i]) {
                nearest[i] = d;
                pal->slot[i] = slot;
            }
            if (nearest[i] > farthest) {
                best = i;
                farthest = nearest[i];
            }
        }
        if (!farthest) break;
    }
    pal->count = slot < limit ? slot + 1 : limit;
}
