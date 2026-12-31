/* Exercise typeahead deterministically. emu2 keyboard scripts normally deliver
 * each key separately, so a scripted editor session cannot force this queue. */
#include <stdio.h>
#include <stdlib.h>
#include <cpm.h>
#include <regs.h>
#include "edkeys.h"
#include "profile.h"

static const unsigned char keys[] = {
    /* Expanded console sends ASCII Backspace and DEL, not scan codes. */
    27, 'x', 27, 'C', 27, 26, 27, 0, '!', 0xe2, 0xe6, 8, 127, 21, 5,
    0xbb, 0xbb, 0xcd, 0xd3, 7, 17, 12, 0xc1, 0xc2, 0xe2, 0xe6, 0xd2, 0xcf, 8, 127 /* raw console */
};
static const unsigned bios_keys[] = {
    0x3b00, 0x3b00, 0x4d00, 0x5300, 0x3078, 0x00e2, 0x00e6,
    0x3062, 0x2166, /* plain b and f share the scans with Alt-B and Alt-F */
    0x3000, 0x2100, 0x7300, 0x7400, 0x5200, 0x4f00, 0x0e08, 0x0e7f
};
static unsigned bios_consumed;
static unsigned consumed;
static int protections; /* Concurrent Ctrl-C and disk-error settings */

int queuedByte(int function, int parameter)
{
    if ((function == 109 && parameter == 0x8e) || (function == 45 && parameter == 255)) {
        ++protections;
        return 0;
    }
    if (function != 6 || parameter != 255 || consumed == sizeof(keys)) {
        puts("Unexpected keyboard read.");
        exit(1);
    }
    return keys[consumed++];
}

int queuedBiosKey(int interrupt, union REGS *in, union REGS *out)
{
    if (interrupt != 0x16 || in->h.ah != 0 ||
        bios_consumed == sizeof(bios_keys) / sizeof(bios_keys[0])) {
        puts("Unexpected BIOS keyboard read.");
        exit(1);
    }
    out->x.ax = bios_keys[bios_consumed++];
    return 0;
}

/* Select each production path through the same version query as startup.
 * The diagnostic links these three input providers in place of hardware. */
static unsigned version;
unsigned bdosver(void) { return version; }

int main(void)
{
    static const int expected[] = {
        27, 'x', ARROW_RIGHT, 27, UNDO_KEY, 27, '!', WORD_LEFT, WORD_RIGHT,
        BACKSPACE_KEY, DEL_KEY, CTRL_KEY('U'), CTRL_KEY('E')
    };
    unsigned i;
    int rows, cols;
    version = 0x0422;
    if (!screenOpen(&rows, &cols))
        return 1;
    for (i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i) {
        if (editorReadKey() != expected[i]) {
            printf("Wrong key at index %u.\n", i);
            return 1;
        }
    }
    version = 0x0431;
    if (!screenOpen(&rows, &cols))
        return 1;
    if (editorReadKey() != HELP_KEY || editorReadKey() != HELP_KEY ||
        editorReadKey() != ARROW_RIGHT || editorReadKey() != DEL_KEY ||
        editorReadKey() != CTRL_KEY('G') || editorReadKey() != CTRL_KEY('Q') ||
        editorReadKey() != HELP_KEY ||
        editorReadKey() != 0 || editorReadKey() != 0 || /* F7, F8 unbound */
        editorReadKey() != WORD_LEFT || editorReadKey() != WORD_RIGHT ||
        editorReadKey() != INSERT_KEY || editorReadKey() != END_KEY ||
        editorReadKey() != BACKSPACE_KEY || editorReadKey() != 0) { /* Ctrl-Backspace */
        puts("Concurrent key translation failed.");
        return 1;
    }
    version = 0x0022;
    if (!screenOpen(&rows, &cols))
        return 1;
    if (editorReadKey() != HELP_KEY || editorReadKey() != HELP_KEY ||
        editorReadKey() != ARROW_RIGHT || editorReadKey() != DEL_KEY || editorReadKey() != 'x' ||
        editorReadKey() != 0xe2 || editorReadKey() != 0xe6 ||
        editorReadKey() != 'b' || editorReadKey() != 'f' ||
        editorReadKey() != WORD_LEFT || editorReadKey() != WORD_RIGHT || /* Alt-B/F */
        editorReadKey() != WORD_LEFT || editorReadKey() != WORD_RIGHT || /* Ctrl-arrows */
        editorReadKey() != INSERT_KEY || editorReadKey() != END_KEY ||
        editorReadKey() != BACKSPACE_KEY || editorReadKey() != 0) { /* Ctrl-Backspace */
        puts("BIOS key translation failed.");
        return 1;
    }
    if (protections != 4) { /* two for each Concurrent open, none on CP/M-86 */
        puts("Console protection failed.");
        return 1;
    }
    puts("KEYS PASS");
    return 0;
}
