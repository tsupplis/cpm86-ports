/* Exercise typeahead deterministically. emu2 keyboard scripts normally deliver
 * each key separately, so a scripted editor session cannot force this queue. */
#include <stdio.h>
#include <stdlib.h>
#include <cpm.h>
#include <regs.h>

static const unsigned char keys[] = {
    27, 'x', 27, 'C', 27, 21, 27, 0, '!', /* expanded console */
    0xbb, 0xbb, 0xcd, 0xd3, 7, 7, 12      /* Concurrent console */
};
static const unsigned bios_keys[] = {0x3b00, 0x3b00, 0x4d00, 0x5300, 0x3078};
static unsigned bios_consumed;
static unsigned consumed;

static int queuedByte(int function, int parameter)
{
    if (function != 6 || parameter != 255 || consumed == sizeof(keys)) {
        puts("Unexpected keyboard read.");
        exit(1);
    }
    return keys[consumed++];
}

static int queuedBiosKey(int interrupt, union REGS *in, union REGS *out)
{
    if (interrupt != 0x16 || in->h.ah != 0 ||
        bios_consumed == sizeof(bios_keys) / sizeof(bios_keys[0])) {
        puts("Unexpected BIOS keyboard read.");
        exit(1);
    }
    out->x.ax = bios_keys[bios_consumed++];
    return 0;
}

#define sysint queuedBiosKey
#define bdos queuedByte
#include "screen.c"
#undef bdos
#undef sysint

int main(void)
{
    static const int expected[] = {27, 'x', ARROW_RIGHT, 27, UNDO_KEY, 27, '!'};
    unsigned i;
    for (i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i) {
        if (editorReadKey() != expected[i]) {
            printf("Wrong key at index %u.\n", i);
            return 1;
        }
    }
    keyboard = CONCURRENT_KEYS;
    if (editorReadKey() != HELP_KEY || editorReadSearchKey() != HELP_KEY ||
        editorReadKey() != ARROW_RIGHT || editorReadKey() != 8 ||
        editorReadKey() != HELP_KEY || editorReadSearchKey() != 27 ||
        editorReadSearchKey() != HELP_KEY) {
        puts("Concurrent key translation failed.");
        return 1;
    }
    keyboard = BIOS_KEYS;
    if (editorReadKey() != HELP_KEY || editorReadSearchKey() != HELP_KEY ||
        editorReadKey() != ARROW_RIGHT || editorReadKey() != 8 || editorReadKey() != 'x') {
        puts("BIOS key translation failed.");
        return 1;
    }
    puts("KEYS PASS");
    return 0;
}
