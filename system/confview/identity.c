/* Identify the operating personality from resident state. Never start a
 * guest, invoke DOS, or infer the active shell from the boot disk. */
#include <stdio.h>
#include <string.h>
#include <x86.h>
#include "util.h"
#include "config.h"

/* The expanded PC BIOS has no BDOS function for its 8080 bridge.
 * Check both writes to the same enable byte in the resident INIT816
 * hook before following the operand. A plain 1.1 kernel has no hook. */
static int single_bridge(void)
{
    int segment, offset;
    unsigned flag;

    bdosx(49, 0, &segment, &offset);
    if (!segment || offset != 0x24a0) return 0;
    if (peekw(0x4c96, segment) != 0xc62e ||
        peekb(0x4c98, segment) != 6 ||
        peekw(0x4ca5, segment) != 0x10d5 ||
        peekw(0x4cab, segment) != 0xc62e ||
        peekb(0x4cad, segment) != 6) return 0;
    flag = peekw(0x4c99, segment);
    return flag >= 0x4c90 && flag == peekw(0x4cae, segment) &&
           peekb(flag, segment) == 1;
}

/* CCP/M 3.1 and CDOS 4.1 keep guest_cpu in the same reserved byte.
 * Require both the NEC processor and an enabled loader. */
static int concurrent_bridge(void)
{
    int segment, offset;

    bdosx(154, 0, &segment, &offset);
    return segment && !offset && peekb(0x9a, segment) == 1;
}

/* P_PDADR returns ES:BX. Parent offsets share the same segment.
 * Only accept a shell name with an optional console number. The bound
 * also stops malformed chains and makes this safe during shell exit. */
static void read_shell(system_config_t *info)
{
    int segment, offset, i, depth;
    unsigned pd;
    char name[9], *suffix;

    bdosx(156, 0, &segment, &offset);
    pd = offset;
    for (depth = 0; segment && pd && pd <= 0xffe0 && depth < 64; ++depth) {
        for (i = 0; i < 8; ++i) {
            name[i] = peekb(pd + 8 + i, segment);
            if (name[i] == ' ' || !name[i]) break;
        }
        name[i] = 0;
        if (strncmp(name, "PCTmp", 5) == 0) suffix = name + 5;
        else if (strncmp(name, "Tmp", 3) == 0) suffix = name + 3;
        else suffix = NULL;
        if (suffix) {
            while (*suffix >= '0' && *suffix <= '9') ++suffix;
            if (!*suffix) {
                strcpy(info->shell, name);
                strcpy(info->mode, name[0] == 'P' ? "PC-MODE" : "Native");
                return;
            }
        }
        pd = peekw(pd + 0x1e, segment);
    }
}

void read_identity(system_config_t *info, int type, int version, int nec)
{
    char *name;
    int segment, result, release;
    int bridge = 0;

    sprintf(info->bdos, "%x.%x", version >> 4, version & 15);
    if (type == 0x10 && version == 0x22) {
        strcpy(info->system, nec && single_bridge() ? "CP/M-816 1.1" : "CP/M-86 1.1");
        return;
    }
    if (type == 0x14 && version >= 0x31 && version <= 0x41)
        read_shell(info);
    if (nec && type == 0x14 && (version == 0x31 || version == 0x41))
        bridge = concurrent_bridge();

    if (type == 0x10 && version == 0x41) name = "DOS Plus";
    else if (type == 0x15) name = "MP/M-86";
    else if (type != 0x14) {
        strcpy(info->system, "CP/M-86");
        return;
    } else if (version <= 0x31)
        name = bridge ? "Concurrent CP/M-816" : "Concurrent CP/M-86";
    else if (version >= 0x66) name = "Multiuser DOS";
    else if (version >= 0x50) name = "Concurrent DOS XM";
    else name = bridge ? "Concurrent DOS (816)" : "Concurrent DOS";

    /* S_OSVER returns the product release in BL, independently of
     * the BDOS interface version returned by function 12. */
    bdosx(163, 0, &segment, &result);
    release = result & 255;
    if (release && release != 255)
        sprintf(info->system, "%s %x.%x", name, release >> 4, release & 15);
    else strcpy(info->system, name);
}
