#include "conio.h"
#include "gfx.h"
#include "host.h"
#include "tube.h"

static const struct tube tubes[] = {
    { MODE_EGA_640X350, 640, 350, 80, 16 },
    { MODE_EGA_640X200, 640, 200, 80, 16 },
    { MODE_VGA_320X200, 320, 200, 40, 16 },
    { MODE_EGA_320X200, 320, 200, 40, 16 },
    { MODE_CGA_320X200, 320, 200, 40, 4 },
    { MODE_HERCULES, 720, 348, 90, 2 }
};

static int available(const struct tube *t, enum tube_detail detail)
{
    int caps = gfx_color_caps();

    switch (t->mode) {
    case MODE_EGA_640X350:
        return detail >= TUBE_640X350 && (caps & (GFX_CAP_EGA_350 | GFX_CAP_VGA));
    case MODE_EGA_640X200:
        return detail >= TUBE_640X200 && (caps & (GFX_CAP_EGA_200 | GFX_CAP_VGA));
    case MODE_VGA_320X200: return caps & GFX_CAP_VGA;
    case MODE_EGA_320X200: return caps & GFX_CAP_EGA_200;
    case MODE_CGA_320X200: return host_color();
    }
    return !host_color();
}

const struct tube *tube_open(enum tube_detail detail, int reduced)
{
    const struct tube *t;

    for (t = tubes; t < tubes + sizeof tubes / sizeof *tubes; t++)
        if (!(reduced && t->colors == 16) && available(t, detail) && gfx_mode(t->mode) == 0) {
            if (t->colors == 4) {
                gfx_palette(0x10);              /* black background, bright inks */
                gfx_palette(CGA_PALETTE_CMW);
            }
            return t;
        }
    return 0;
}

int tube_color(const struct tube *tube, const unsigned char *sixteen,
               const unsigned char *four, int ink)
{
    switch (tube->colors) {
    case 16: return sixteen[ink];
    case 4: return four[ink];
    }
    return ink != 0;
}

void tube_close(void)
{
    gfx_mode(MODE_TEXT);
    clrscr();
}
