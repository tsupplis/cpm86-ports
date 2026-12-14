/* Optional IBM PC ROM services for single-user CP/M-86. Never enter
 * this module from Concurrent or an unidentified operating system. */
#include <stdio.h>
#include <string.h>
#include <regs.h>
#include "config.h"

static void read_video(system_config_t *info)
{
    union REGS r;
    int i, mode, vga;

    memset(&r, 0, sizeof(r));
    r.h.ah = 0x0f;
    int86(0x10, &r, &r);
    mode = r.h.al & 127;
    r.x.ax = 0x1a00;
    r.x.bx = 0;
    int86(0x10, &r, &r);
    vga = r.h.al == 0x1a && (r.h.bl == 7 || r.h.bl == 8);

    /* A BIOS without the EGA query leaves the invalid BL sentinel.
     * VGA compatibility values need not describe physical VGA memory. */
    r.x.ax = 0x1200;
    r.x.bx = 0xff10;
    r.x.cx = 0xffff;
    int86(0x10, &r, &r);
    if (vga || r.h.bl <= 3) {
        strcpy(info->adapter, vga ? "VGA" : "EGA");
        strcpy(info->video_address, "A000h");
        if (!vga) {
            sprintf(info->video_ram, "%uK", (r.h.bl + 1) * 64);
            if (r.h.cl < 16)
                for (i = 0; i < 4; ++i)
                    info->switches[i] = r.h.cl & (8 >> i) ? '1' : '0';
        }
    } else if (mode <= 7) {
        strcpy(info->adapter, mode == 7 ? "MDA compatible" : "CGA compatible");
        strcpy(info->video_address, mode == 7 ? "B000h" : "B800h");
    }
}

void read_bios(system_config_t *info)
{
    union REGS r;

    read_video(info);
    memset(&r, 0, sizeof(r));
    r.x.ax = 0x8800;
    if (!(int86(0x15, &r, &r) & 1) && r.x.ax && r.x.ax != 0x8800)
        sprintf(info->extended, "%uK", r.x.ax);

    r.x.ax = 0x0200;
    r.x.cx = 0xffff;
    if (!(int86(0x1a, &r, &r) & 1) && r.h.ch <= 0x23 && r.h.cl <= 0x59)
        strcpy(info->clock, "CMOS Clock");

    r.x.ax = 0x0800;
    r.x.dx = 0x80;
    r.x.cx = 0;
    if (!(int86(0x13, &r, &r) & 1) && (r.h.cl & 63) && r.h.dl && r.h.dl <= 128)
        sprintf(info->hard, "%u", r.h.dl);
}
