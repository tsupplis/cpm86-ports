/* The PC BIOS data area and ROM are readable without invoking hardware
 * interrupts. No device reset, destructive memory test or port writes. */
#include <stdio.h>
#include <string.h>
#include <x86.h>
#include "config.h"

#define BDA 0x40
#define ROM 0xf000

int cpu_class(void);
int rom_find(char *signature);

static char *bios_name(void)
{
    static char *signature[] = {
        "COPR. IBM", "IBM CORP", "PHOENIX", "AMERICAN MEGATRENDS",
        "AWARD", "SEABIOS", "COMPAQ"
    };
    static char *vendor[] = {
        "IBM", "IBM", "Phoenix", "American Megatrends",
        "Award", "SeaBIOS", "Compaq"
    };
    int i;

    for (i = 0; i < sizeof(signature) / sizeof(signature[0]); ++i)
        if (rom_find(signature[i])) return vendor[i];
    return "";
}

static void bios_date(char *date)
{
    int i, c;

    for (i = 0; i < 8; ++i) {
        c = peekb(0xfff5 + i, ROM);
        if ((i == 2 || i == 5) ? c != '/' : (c < '0' || c > '9')) {
            date[0] = 0;
            return;
        }
        date[i] = c;
    }
    date[8] = 0;
}

/* At most four COM or three LPT addresses. The next word after LPT3
 * can be an extended BIOS data segment rather than another port. */
static void read_ports(char *list, char *name, int offset, int count)
{
    int i;
    unsigned port;

    for (i = 0; i < count; ++i) {
        port = peekw(offset + 2 * i, BDA);
        if (port)
            sprintf(list + strlen(list), "%s%s%d=%Xh", *list ? ", " : "",
                    name, i + 1, port);
    }
    if (!*list) strcpy(list, "None");
}

/* Return whether this CPU can execute the native 8080 bridge. */
int read_machine(system_config_t *info)
{
    static char *cpu[] = {"8086/8088", "80186/80188", "80286",
                          "80386", "80486 or later", "NEC V20/V30"};
    int index = cpu_class();
    int model = peekb(0xfffe, ROM);
    unsigned equipment = peekw(0x10, BDA);
    unsigned kb = peekw(0x13, BDA);

    strcpy(info->vendor, bios_name());
    bios_date(info->date);
    sprintf(info->processor, "%s%s", cpu[index],
            model == 0xfc ? " AT Machine" :
            model == 0xfe || model == 0xfb ? " XT Machine" :
            model == 0xff ? " PC" : "");
    strcpy(info->math, equipment & 2 ? "Present" : "None");
    if (kb && kb <= 640) sprintf(info->base, "%uK", kb);
    if (equipment & 1) {
        info->floppy_count = 1 + ((equipment >> 6) & 3);
        sprintf(info->floppy, "%u", info->floppy_count);
    }
    else strcpy(info->floppy, "None");
    if (equipment & 0x1000) strcpy(info->game, "Present");
    read_ports(info->parallel, "LPT", 8, 3);
    read_ports(info->serial, "COM", 0, 4);
    return index == 5;
}
