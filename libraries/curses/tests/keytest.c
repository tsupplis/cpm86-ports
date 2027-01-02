/* Public domain. Keys typed while painting, before a flush, and function
 * keys, and a full repaint. tools/test-curses-pce.py types them and reads the screen. */
#include <curses.h>

/* Show the codes of the waiting keys, then wait for one more key. */
static void show(const char *title)
{
    int key;

    nodelay(stdscr, TRUE);
    mvprintw(1, 0, "%s:", title);
    while ((key = getch()) != ERR)
        printw(" %d", key);
    printw(" END");
    clrtoeol();
    refresh();
    nodelay(stdscr, FALSE);
    getch();
}

int main(void)
{
    int pass, row, key;
    const char *stray;

    initscr();
    noecho();
    keypad(stdscr, TRUE);
    /* FDh is the first character that direct console output cannot print. */
    for (pass = 0; pass < 20; pass++)
    {
        for (row = 2; row < 22; row++)
            mvhline(row, 0, 0xfd | (pass & 1 ? A_REVERSE : 0), 79);
        mvprintw(0, 0, "PAINTING %d", pass);
        refresh();
    }
    /* Output that curses does not know of goes at the next full repaint. */
    for (stray = "STRAY"; *stray; stray++)
        bdos(6, *stray);
    clearok(stdscr, TRUE);
    show("PAINTED");

    mvprintw(0, 0, "TYPE AHEAD   ");
    refresh();
    napms(3000);
    flushinp();
    show("FLUSHED");

    mvprintw(0, 0, "KEYS:");
    refresh();
    while ((key = getch()) != 'q')
    {
        printw(" %d", key);
        refresh();
    }
    endwin();
    delscreen(SP);
    puts("KEYTEST DONE");
    return 0;
}
