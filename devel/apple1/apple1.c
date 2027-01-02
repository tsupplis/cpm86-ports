/* Apple 1 emulator for CP/M-86 and Concurrent CP/M-86. */
#include <stdio.h>
#include "console.h"
#include "machine.h"
#include "tape.h"

/* Instructions between two looks at the keyboard. */
#define BURST 256

/* Run until ^X. While the tape plays, only the control keys work. */
static void operate(int playing)
{
    int key;

    machine_reset();
    for (;;) {
        machine_run(BURST);
        key = console_key();
        if (key == KEY_EXIT)
            return;
        if (key == KEY_RESET) {
            machine_reset();
            playing = 0;
        } else if (key == KEY_CLEAR)
            console_clear();
        else if (playing) {
            if (machine_ready()) {
                key = tape_key();
                if (key < 0)
                    playing = 0;
                else
                    machine_press(key);
            }
        } else if (key)
            machine_press(key);
        else if (machine_idle())
            console_pause();
    }
}

int main(int argc, char **argv)
{
    int playing = argc == 2;
    int opened;

    if (argc > 2) {
        fprintf(stderr, "usage: apple1 [file]\n");
        return 1;
    }
    if (!machine_open()) {
        fprintf(stderr, "apple1: the EXTRA group with the ROMs is missing\n");
        return 1;
    }
    if (playing && !tape_open(argv[1])) {
        fprintf(stderr, "apple1: cannot open %s\n", argv[1]);
        return 1;
    }
    opened = console_open();
    if (opened) {
        operate(playing);
        console_close();
    } else
        fprintf(stderr, "apple1: not enough memory\n");
    if (playing)
        tape_close();
    return !opened;
}
