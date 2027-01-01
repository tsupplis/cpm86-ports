#include "conio.h"
#include "host.h"
#include "keys.h"

#define ESC 27
#define CTRL_C 3

static int raw;         /* the console sends PC scan codes with bit 7 set */

void keys_open(void)
{
    raw = host_concurrent();
    if (raw)
        cputs("\0336");         /* bypass the programmable function keys */
    conout_direct(host_output_eats_keys());
}

void keys_close(void)
{
    if (raw)
        cputs("\0337");
    conout_direct(0);
}

static int scan_key(int code)
{
    switch (code) {
    case 0xc8: return 'w';
    case 0xd0: return 's';
    case 0xcb: return 'a';
    case 0xcd: return 'd';
    }
    return 0;
}

/* The last character of ESC A, ESC [ A or ESC O A; 0 for any other. */
static int cursor_key(int c)
{
    switch (c) {
    case 'A': return 'w';
    case 'B': return 's';
    case 'C': return 'd';
    case 'D': return 'a';
    }
    return 0;
}

static int plain_key(int c)
{
    return c == CTRL_C ? 'q' : c;
}

int keys_read(void)
{
    static int prefix;          /* characters of an escape sequence so far */
    int c;

    while (kbhit()) {
        c = getch() & 255;
        if (raw && (c & 0x80)) {
            c = scan_key(c);
            if (c)
                return c;
        } else if (c == ESC)
            prefix = 1;
        else if (prefix == 1 && (c == '[' || c == 'O'))
            prefix = 2;
        else if (prefix) {
            prefix = 0;
            return cursor_key(c) ? cursor_key(c) : plain_key(c);
        } else
            return plain_key(c);
    }
    return 0;
}
