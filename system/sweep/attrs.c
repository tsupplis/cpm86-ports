/* Translate the attributes of one named directory entry. No search state
 * or process user area is shared with the browser's directory snapshot. */
#include <stdio.h>
#include <cpm.h>
#include <string.h>
#include <regs.h>
#include <x86.h>
#include <util.h>
#include <dirent.h>
#include "attrs.h"

static int fat_drive(unsigned char *fcb)
{
    bdos(26, 0x80);
    return osver() >= 0x31 && dirent_is_fat(fcb[0] - 1);
}

int attrs_read(const char *path)
{
    unsigned char fcb[36], *entry;
    int i, slot, old, user, fat, flags = 0, es, bx;
    memset(fcb, 0, sizeof(fcb));
    user = fcbinit((char *)path, fcb);
    if (user < 0)
        return ATTR_ERROR;
    old = bdos(32, 255);
    bdos(32, user);
    fat = fat_drive(fcb);
    slot = bdosx(17, (int)fcb, &es, &bx);
    bdos(32, old);
    if ((slot & 255) == 255)
        /* util.lib exposes AL and the full result in BX. Classic BDOS
         * only defines AL for directory searches. */
        return (bx & 0xff00) && osver() >= 0x30 ? ATTR_ERROR : ATTR_ABSENT;
    slot &= 255;
    if (slot > 3)
        return ATTR_ERROR;
    entry = (unsigned char *)(0x80 + slot * 32);
    if (fat && entry[16] == entry[17] && (entry[16] & 0xc0) == 0xc0)
        return ATTR_ERROR;
    if (fat && entry[16] == entry[17] && (entry[16] & 0xa0) == 0xa0)
        flags |= ATTR_HIDDEN;
    for (i = 0; i < 3; ++i)
        if (entry[9 + i] & 128)
            flags |= 1 << i;
    for (i = 0; i < (fat ? 3 : 4); ++i)
        if (entry[1 + i] & 128)
            flags |= 16 << i;
    return flags;
}

/* BDOS 30 cannot change FAT HIDDEN. Some CDOS kernels provide a masked
 * update via 230. Require the versioned capability signature before using
 * it; a kernel that just returns zero for an unknown call is insufficient. */
static int hidden_call(unsigned char *fcb, int operation, int value)
{
    unsigned packet[8];
    union REGS regs;
    struct SREGS segments;
    segread(&segments);
    memset(packet, 0, sizeof(packet));
    packet[0] = sizeof(packet);
    packet[1] = 1;
    packet[2] = operation;
    packet[3] = (unsigned)fcb;
    packet[4] = segments.ds;
    packet[5] = operation ? 2 : 0;
    packet[6] = value ? 2 : 0;
    memset(&regs, 0, sizeof(regs));
    /* Aztec loads DS and ES from this block. DS:DX addresses the packet,
     * independently of the segment:offset FCB address inside the packet. */
    regs.x.ds = segments.ds;
    regs.x.es = segments.es;
    regs.x.cx = 230;
    regs.x.dx = (unsigned)packet;
    int86(0xe0, &regs, &regs);
    if (regs.x.ax || regs.x.bx || !(packet[5] & 2))
        return 0;
    return operation ? (packet[6] & 2) == (value ? 2 : 0) : packet[6] == 0x4146;
}

int attrs_supported(const char *target, int flags)
{
    unsigned char fcb[36];
    int fat;
    if (!(flags & (ATTR_HIDDEN | 128)))
        return 1;
    fcbinit((char *)target, fcb);
    fat = fat_drive(fcb);
    if (fat && (flags & 128))
        return 0;
    return !(flags & ATTR_HIDDEN) || (fat && hidden_call(fcb, 0, 0));
}

int attrs_write(const char *path, int flags)
{
    unsigned char fcb[36];
    int old, user, i, ok = 1, current = attrs_read(path);
    if (current == flags)
        return 1;
    if (current < 0)
        return 0;
    memset(fcb, 0, sizeof(fcb));
    user = fcbinit((char *)path, fcb);
    old = bdos(32, 255);
    bdos(32, user);
    if ((current ^ flags) & ATTR_HIDDEN)
        ok = hidden_call(fcb, 0, 0) && hidden_call(fcb, 2, flags & ATTR_HIDDEN);
    if (ok && ((current ^ flags) & ~ATTR_HIDDEN)) {
        for (i = 0; i < 4; ++i)
            if (flags & (16 << i))
                fcb[1 + i] |= 128;
        for (i = 0; i < 3; ++i)
            if (flags & (1 << i))
                fcb[9 + i] |= 128;
        ok = bdos(30, (int)fcb) != 255;
    }
    bdos(32, old);
    return ok && attrs_read(path) == flags;
}
