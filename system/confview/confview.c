/* CONFVIEW prints a single report to standard output. Keep hardware
 * selection and probing out of the layout so redirection works as usual. */
#include <stdio.h>
#include "config.h"

static system_config_t config;

/* Long single-column values (port and drive lists) use the whole row. */
static void print_row(char *label, char *value, char *other, char *second)
{
    if (*value && *second)
        printf("%18s: %-23s %14s: %s\n", label, value, other, second);
    else if (*value)
        printf("%18s: %s\n", label, value);
    else if (*second)
        printf("%18s: %s\n", other, second);
}

int main(void)
{
    int i, nec = read_machine(&config);

    read_system(&config, nec);
    print_row("Operating System", config.system, "BDOS Version", config.bdos);
    print_row("Command Processor", config.shell, "Personality", config.mode);
    print_row("ROM BIOS", config.vendor, "BIOS Date", config.date);
    print_row("Processor Type", config.processor, "", "");
    print_row("Math Coprocessor", config.math, "", "");
    print_row("Base Memory", config.base, "Free Memory", config.free_ram);
    print_row("Process Limit", config.limit, "Usable", config.usable);
    print_row("Largest Now", config.largest_now, "", "");
    print_row("Extended Memory", config.extended, "", "");
    print_row("Video Adapter", config.adapter, "EGA Switches", config.switches);
    print_row("Video Address", config.video_address, "Video RAM Size", config.video_ram);
    print_row("Current Drive", config.current, "User Area", config.user);
    print_row("Logged Drives", config.logged, "", "");
    print_row("Floppy Drive(s)", config.floppy, "Hard Drive(s)", config.hard);
    for (i = 0; i < 4; ++i)
        if (*config.floppy_type[i])
            printf("%18s: Drive %d = %s\n", "Floppy Type", i, config.floppy_type[i]);
    for (i = 0; i < 128; ++i)
        if (config.hard_mb[i])
            printf("%18s: Drive %d = %uM\n", "Hard Disk Size", i, config.hard_mb[i]);
    print_row("Clock/Calendar", config.clock, "", "");
    print_row("Parallel Port(s)", config.parallel, "", "");
    print_row("Serial Port(s)", config.serial, "", "");
    print_row("Game Port", config.game, "", "");
    return 0;
}
