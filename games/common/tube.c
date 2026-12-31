#include "conio.h"
#include "gfx.h"
#include "host.h"
#include "tube.h"

static const struct tube tubes[] = {
    { MODE_VGA_320X200, 320, 200, 40, 16 },
    { MODE_EGA_320X200, 320, 200, 40, 16 },
    { MODE_CGA_320X200, 320, 200, 40, 4 },
    { MODE_HERCULES, 720, 348, 90, 2 }
};

static int available(const struct tube *t)
{
    int caps = gfx_color_caps();

    switch (t->mode) {
    case MODE_VGA_320X200: return caps & GFX_CAP_VGA;
    case MODE_EGA_320X200: return caps & GFX_CAP_EGA_200;
    case MODE_CGA_320X200: return host_color();
    }
    return !host_color();
}

const struct tube *tube_open(int reduced)
{
    const struct tube *t;

    for (t = tubes; t < tubes + sizeof tubes / sizeof *tubes; t++)
        if (!(reduced && t->colors == 16) && available(t) && gfx_mode(t->mode) == 0) {
            if (t->colors == 4) {
                gfx_palette(0x10);              /* black background, bright inks */
                gfx_palette(CGA_PALETTE_CMW);
            }
            return t;
        }
    return 0;
}

void tube_close(void)
{
    gfx_mode(MODE_TEXT);
    clrscr();
}
