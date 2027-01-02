/* Public domain. The smallest useful program: test.py limits its size. */
#include <curses.h>

int main(void)
{
    initscr();
    noecho();
    keypad(stdscr, TRUE);
    mvaddstr(1, 1, "hello");
    refresh();
    getch();
    endwin();
    return 0;
}
