/* Public domain. Exercise the installed application's normal library API. */
#include <curses.h>

int main(void)
{
    static const chtype grid[][3] = {
        {ACS_ULCORNER, ACS_TTEE, ACS_URCORNER},
        {ACS_LTEE, ACS_PLUS, ACS_RTEE},
        {ACS_LLCORNER, ACS_BTEE, ACS_LRCORNER}
    };
    int key, row;
    if (!initscr())
        return 1;
    noecho();
    keypad(stdscr, (bool)TRUE);
    box(stdscr, (chtype)0, (chtype)0);
    for (row = 0; row < 3; ++row)
        mvaddchnstr(12 + row, 38, grid[row], 3);
    mvaddstr(3, 5, "PDCurses on CP/M-86");
    mvaddstr(5, 5, "Press Q to exit");
    mvaddstr(7, 5, "Try the arrows, Home, End, PgUp and PgDn");
    refresh();
    do {
        const char *name;
        key = getch();
        switch (key)
        {
        case KEY_UP:    name = "UP"; break;
        case KEY_DOWN:  name = "DOWN"; break;
        case KEY_RIGHT: name = "RIGHT"; break;
        case KEY_LEFT:  name = "LEFT"; break;
        case KEY_HOME:  name = "HOME"; break;
        case KEY_END:   name = "END"; break;
        case KEY_PPAGE: name = "PAGEUP"; break;
        case KEY_NPAGE: name = "PAGEDOWN"; break;
        default:        name = ""; break;
        }
        mvaddstr(9, 5, "        ");
        mvaddstr(9, 5, name);
        refresh();
    } while (key != 'Q' && key != 'q');
    endwin();
    delscreen(SP);
    puts("PDCurses smoke passed");
    return 0;
}
