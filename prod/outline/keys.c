#include <stdio.h>
#include "conio.h"
#include "util.h"
#include "keys.h"

/* Prompts and outline navigation consume the same key codes. On Concurrent
 * systems the console supplies high-bit navigation keys. Other terminals
 * may send an Escape prefix. pending holds a byte read while testing it. */
static int concurrent, pending;

void keys_open(void)
{
    concurrent = osver() >= 0x30 && (ostype() & (1 | OSTYPE_MULTIUSER));
    conout_direct(1);
    cursor(CURSOR_OFF);
    if (concurrent)
        cputs("\0336");
}

void keys_close(void)
{
    cursor(CURSOR_ON);
    if (concurrent)
        cputs("\0337");
    conout_direct(0);
}

static int decode_key(void)
{
    int c = pending;
    pending = 0;
    if (!c)
        c = getch();
    if (concurrent) {
        switch (c) {
        case 0xc8:
            return K_UP;
        case 0xd0:
            return K_DOWN;
        case 0xcd:
            return K_RIGHT;
        case 0xcb:
            return K_LEFT;
        case 0xc7:
            return K_HOME;
        case 0xcf:
            return K_END;
        case 0xc9:
            return K_PGUP;
        case 0xd1:
            return K_PGDN;
        case 0xd2:
            return K_IGNORE;
        case 0xd3:
            return K_DELETE;
        }
    }
    if (c == K_CTRL_Z)
        return K_END;
    if (c == K_LINEFEED)
        return K_PGDN;
    if (c == K_DEL_BYTE)
        return K_DELETE;
    if (c != K_ESCAPE || !kbhit())
        return c;
    c = getch();
    if ((c == '[' || c == 'O') && kbhit())
        c = getch();
    switch (c) {
    case 'H':
        return K_HOME;
    case 'L':
        return K_IGNORE;
    case 'I':
        return K_PGUP;
    case 'A':
        return K_UP;
    case 'B':
        return K_DOWN;
    case 'C':
        return K_RIGHT;
    case 'D':
        return K_LEFT;
    default:
        /* Treat an unrecognized suffix as the next keystroke. A plain Esc
         * can then cancel the editor without eating the following command. */
        pending = c;
        return K_ESCAPE;
    }
}

/* All Outline prompts wait here after positioning the cursor. Keep it
 * visible during input and hidden while the caller updates the display. */
int read_key(void)
{
    int key;
    cursor(CURSOR_ON);
    key = decode_key();
    cursor(CURSOR_OFF);
    return key;
}
