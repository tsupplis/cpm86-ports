/* Native BDOS queries. Keep the BIOS allow-list narrow: an unhandled
 * interrupt can terminate a Concurrent process instead of returning CF. */
#include <stdio.h>
#include <string.h>
#include <cpm.h>
#include "util.h"
#include "gfx.h"
#include "config.h"

static void read_drives(system_config_t *info)
{
    int segment, vector, i;
    char *p = info->logged;

    sprintf(info->current, "%c:", 'A' + (getcurdrv() & 15));
    sprintf(info->user, "%u", bdos(32, 255) & 255);
    /* The login vector avoids selecting drives or waking empty units. */
    bdosx(24, 0, &segment, &vector);
    for (i = 0; i < 16; ++i) {
        if (!(vector & (1U << i))) continue;
        if (p != info->logged) *p++ = ' ';
        *p++ = 'A' + i;
        *p++ = ':';
    }
    *p = 0;
}

void read_system(system_config_t *info, int nec)
{
    int type = ostype(), version = osver(), caps;

    read_identity(info, type, version, nec);
    read_drives(info);
    read_memory(info, type, version);

    if (type == 0x10 && version == 0x22)
        read_bios(info);
    else if (type == 0x14 && (version == 0x31 || version == 0x41)) {
        /* Only these versions use the XIOS path of gfx_color_caps().
         * Other versions can route the same API through INT 10h. */
        caps = gfx_color_caps();
        if (caps & GFX_CAP_VGA) strcpy(info->adapter, "VGA");
        else if (caps & GFX_CAP_EGA_200) strcpy(info->adapter, "EGA");
    }
}
