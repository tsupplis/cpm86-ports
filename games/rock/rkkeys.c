#include <stdio.h>
#include "conio.h"
#include "util.h"
#include "rkhost.h"
#include "rkkeys.h"

#define ESC 27
#define CTRL_C 3

#define CPM86_1 0x22

static int raw;         /* the console sends PC scan codes with bit 7 set */

void keys_open(void)
{
    raw = host_concurrent();
    if (raw)
        cputs("\0336");         /* bypass the programmable function keys */
    /* Normal output of CP/M-86 1.1 swallows keys that are typed ahead. */
    conout_direct(osver() == CPM86_1);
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

/* The last character of ESC A, ESC [ A or ESC O A. */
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

int keys_read(void)
{
    static int prefix;          /* characters of an escape sequence so far */
    int c;

    while (kbhit()) {
        c = getch() & 255;
        if (raw && (c & 0x80))
            return scan_key(c);
        if (c == ESC)
            prefix = 1;
        else if (prefix == 1 && (c == '[' || c == 'O'))
            prefix = 2;
        else if (prefix) {
            prefix = 0;
            return cursor_key(c);
        } else if (c == CTRL_C)
            return 'q';
        else
            return c >= 'A' && c <= 'Z' ? c + 'a' - 'A' : c;
    }
    return 0;
}
