/* Optional IBM PC ROM services for single-user CP/M-86. Never enter
 * this module from Concurrent or an unidentified operating system. */
#include <stdio.h>
#include <string.h>
#include <regs.h>
#include "config.h"

/* The EGA compatibility query tops out at 256K. Only a successful
 * VBE controller query establishes how much RAM a VGA board carries. */
static void read_vga_memory(system_config_t *info)
{
    static unsigned char data[512];
    struct SREGS segments;
    union REGS r;
    unsigned blocks;

    segread(&segments);
    memset(&r, 0, sizeof(r));
    r.x.es = segments.ds;
    r.x.di = (unsigned)data;
    r.x.ax = 0x4f00;
    int86(0x10, &r, &r);
    if (r.x.ax != 0x004f || memcmp(data, "VESA", 4)) return;
    blocks = data[18] + ((unsigned)data[19] << 8);
    if (blocks) sprintf(info->video_ram, "%luK", 64UL * blocks);
}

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
        if (r.h.bl <= 3 && r.h.cl < 16)
            for (i = 0; i < 4; ++i)
                info->switches[i] = r.h.cl & (8 >> i) ? '1' : '0';
        if (vga) read_vga_memory(info);
        else sprintf(info->video_ram, "%uK", (r.h.bl + 1) * 64);
    } else if (mode <= 7) {
        strcpy(info->adapter, mode == 7 ? "MDA compatible" : "CGA compatible");
        strcpy(info->video_address, mode == 7 ? "B000h" : "B800h");
    }
}

/* BIOS ordinals are physical drives, independent of CP/M letters.
 * Function 08h reads geometry without selecting a disk through BDOS. */
static void read_disks(system_config_t *info)
{
    static char *types[] = {"", "360K (5.25 in)", "1.2M (5.25 in)",
                            "720K (3.5 in)", "1.44M (3.5 in)", "2.88M (3.5 in)"};
    int i, count;
    unsigned cylinders;
    unsigned long sectors;
    union REGS r;

    count = 1;
    for (i = 0; i < count; ++i) {
        memset(&r, 0, sizeof(r));
        r.x.ax = 0x0800;
        r.x.dx = 0x80 + i;
        if ((int86(0x13, &r, &r) & 1) || !(r.h.cl & 63)) continue;
        if (!i) {
            if (!r.h.dl || r.h.dl > 128) break;
            count = r.h.dl;
            sprintf(info->hard, "%u", count);
        }
        cylinders = 1 + r.h.ch + ((r.h.cl & 0xc0) << 2);
        sectors = (unsigned long)cylinders * (r.h.dh + 1) * (r.h.cl & 63);
        info->hard_mb[i] = (unsigned)((sectors + 1024) / 2048);
    }
    for (i = 0; i < info->floppy_count; ++i) {
        memset(&r, 0, sizeof(r));
        r.x.ax = 0x0800;
        r.x.dx = i;
        if (!(int86(0x13, &r, &r) & 1) && r.h.bl <= 5)
            strcpy(info->floppy_type[i], types[r.h.bl]);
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

    read_disks(info);
}
