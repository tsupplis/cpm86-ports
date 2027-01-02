#include <curses.h>
#undef KEY_EXIT
#undef KEY_RESET
#undef KEY_CLEAR
#include "console.h"
#include "machine.h"

#define ROWS 24
#define COLUMNS 40
#define LEFT 20
#define HELP_LEFT 64
#define PAUSE_MS 20

static WINDOW *tube;

int console_open(void)
{
    if (!initscr())
        return 0;
    raw();
    noecho();
    nonl();
    tube = newwin(ROWS, COLUMNS, 0, LEFT);
    if (!tube) {
        endwin();
        return 0;
    }
    scrollok(tube, (bool)TRUE);
    nodelay(tube, (bool)TRUE);
    mvaddstr(0, HELP_LEFT, "^R Reset");
    mvaddstr(1, HELP_LEFT, "^L Clear screen");
    mvaddstr(2, HELP_LEFT, "^X Exit");
    refresh();
    return 1;
}

void console_close(void)
{
    delwin(tube);
    endwin();
}

int console_key(void)
{
    int key = wgetch(tube);

    if (key == ERR || key > 127)
        return 0;
    if (key == '\n')
        return '\r';
    /* The Apple 1 has no backspace. Its programs take _ as rubout. */
    if (key == '\b' || key == 127)
        return '_';
    return key;
}

void console_clear(void)
{
    werase(tube);
}

void console_pause(void)
{
    napms(PAUSE_MS);
}

/* The character generator holds 64 symbols, 20 to 5F hex. The monitor
 * writes 7F to the port at reset to set its direction. */
void display_char(int ch)
{
    if (ch == '\r')
        waddch(tube, (chtype)'\n');
    else if (ch >= ' ' && ch != 0x7f)
        waddch(tube, (chtype)(ch < 0x60 ? ch : ch - 0x20));
}
