/* Run the 6502 functional test on cpu.asm in a bare EXTRA group. The test
 * echoes S at the end. A failure loops on one instruction. */
#include <stdio.h>
#include <regs.h>
#include <x86.h>
#include "bus.h"
#include "cpu.h"
#include "tape.h"

#define EXTRA_SEGMENT 0x0f
#define TEST_NUMBER 0x200       /* The test keeps its progress here. */
#define DISPLAY 0xd012
#define BURST 10000
#define BURSTS 3500             /* The test takes about 31 million. */

static unsigned memory;
static int shown;

unsigned bus_read(unsigned address)
{
    return 0;
}

void bus_write(unsigned address, unsigned value)
{
    if (address == DISPLAY)
        shown = value & 0x7f;
    else
        pokeb(address, memory, value);
}

int main(int argc, char **argv)
{
    struct SREGS regs;
    int bursts;

    segread(&regs);
    memory = peekw(EXTRA_SEGMENT, regs.ds);
    if (!memory || argc != 2 || !tape_open(argv[1])) {
        printf("usage: cputest functest.woz\n");
        return 1;
    }
    tape_key();                 /* Loads the file, which is all bytes. */
    tape_close();
    cpu_open(memory);
    cpu_reset();
    for (bursts = 0; bursts < BURSTS && !shown; bursts++)
        cpu_run(BURST);
    if (shown == 'S')
        printf("6502 functional test passed\n");
    else
        printf("6502 functional test failed in test %02x\n",
            peekb(TEST_NUMBER, memory) & 255);
    return shown != 'S';
}
