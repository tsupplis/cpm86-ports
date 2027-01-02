#include <ctype.h>
#include <regs.h>
#include <x86.h>
#include "machine.h"
#include "bus.h"
#include "cpu.h"

/* The EXTRA group is the 64K address space of the 6502. The loader leaves
 * BASIC and then the monitor at its start. The base page at the start of
 * DATA holds its segment. cmdseg of util.lib checks a 32-bit position for
 * every byte, which is too slow for a processor. */
#define EXTRA_SEGMENT 0x0f

#define BASIC_START 0xe000
#define BASIC_SIZE 0x1000
#define MONITOR_START 0xff00
#define MONITOR_SIZE 0x100

/* PIA registers. Bit 7 of KEY_STATUS reports a key, and bit 7 of DISPLAY a
 * busy screen, which this one never is. */
#define PIA_PAGE 0xd000
#define KEY_DATA 0xd010
#define KEY_STATUS 0xd011
#define DISPLAY 0xd012

static unsigned memory;
static int key, key_waits;
static unsigned empty_polls, run_length;

int machine_open(void)
{
    struct SREGS regs;

    segread(&regs);
    memory = peekw(EXTRA_SEGMENT, regs.ds);
    if (!memory)
        return 0;
    cpu_open(memory);
    movblock(0, memory, BASIC_START, memory, BASIC_SIZE);
    movblock(BASIC_SIZE, memory, MONITOR_START, memory, MONITOR_SIZE);
    return 1;
}

unsigned bus_read(unsigned address)
{
    if (address == KEY_DATA) {
        key_waits = 0;
        return key | 0x80;
    }
    if (address == KEY_STATUS) {
        if (key_waits)
            return 0x80;
        empty_polls++;
    }
    return 0;
}

void bus_write(unsigned address, unsigned value)
{
    if ((address & 0xff00) == PIA_PAGE) {
        if (address == DISPLAY)
            display_char(value & 0x7f);
    } else if (address < MONITOR_START)
        pokeb(address, memory, value);
}

void machine_reset(void)
{
    key_waits = 0;
    cpu_reset();
}

void machine_run(unsigned count)
{
    empty_polls = 0;
    run_length = count;
    cpu_run(count);
}

/* A waiting loop takes two instructions for each poll. */
int machine_idle(void)
{
    return empty_polls > run_length / 4;
}

int machine_ready(void)
{
    return !key_waits;
}

void machine_press(int ch)
{
    key = toupper(ch);
    key_waits = 1;
}
