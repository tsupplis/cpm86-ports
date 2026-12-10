/* Exercise typeahead deterministically. emu2 keyboard scripts normally deliver
 * each key separately, so a scripted editor session cannot force this queue. */
#include <stdio.h>
#include <stdlib.h>
#include <cpm.h>

static const unsigned char keys[] = {27, 'x', 27, 'C', 27, 21, 27, 0, '!'};
static unsigned consumed;

static int queuedByte(int function, int parameter)
{
    if (function != 6 || parameter != 255 || consumed == sizeof(keys)) {
        puts("Unexpected keyboard read.");
        exit(1);
    }
    return keys[consumed++];
}

#define bdos queuedByte
#include "screen.c"
#undef bdos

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
    puts("KEYS PASS");
    return 0;
}
