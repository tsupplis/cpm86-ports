/* Start-up: the options and the choice of the screen. */
#include <stdio.h>
#include "trkterm.h"
#if defined(__CPM86__)
#include "option.h"
#include "trkview.h"
#endif

int main(int argc, char **argv)
{
#if defined(__CPM86__)
    int reduced = argc == 2 && option_is(argv[1], "C");
    int terminal = argc == 2 && option_is(argv[1], "T");
    const struct screen *graphics;

    if (argc > 1 && !reduced && !terminal) {
        puts("Usage: TREK [-c|-t]");
        return 1;
    }
    graphics = terminal ? 0 : view_open(reduced);
    trek_play(graphics ? graphics : terminal_open(1));
    if (graphics) view_close();
#else
    (void)argc; (void)argv;
    trek_play(terminal_open(0));
#endif
    return 0;
}
