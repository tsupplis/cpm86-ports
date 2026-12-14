/* Native BDOS queries. Keep the BIOS allow-list narrow: an unhandled
 * interrupt can terminate a Concurrent process instead of returning CF. */
#include <stdio.h>
#include <string.h>
#include <cpm.h>
#include "util.h"
#include "gfx.h"
#include "config.h"

typedef struct {
    unsigned base, length;
    unsigned char extra;
} memory_block_t;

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
    memory_block_t block;

    read_identity(info, type, version, nec);
    read_drives(info);

    /* Concurrent GET MAX MEM actually allocates the block. Return only
     * this segment immediately, before formatting or console output. */
    block.base = block.extra = 0;
    block.length = 0xfffe;
    if (bdos(53, (int)&block) == 0 && block.length < 0xfffe) {
        unsigned paragraphs = block.length;

        block.extra = 0;
        if (!(type & OSTYPE_MULTIUSER) || !bdos(57, (int)&block))
            sprintf(info->largest, "%uK", paragraphs / 64);
    }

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
