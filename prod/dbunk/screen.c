/* DBUNK's sole interactive console. PDCurses owns keyboard decoding,
 * VT52 rendering and restoration of the calling console's key mode. */
#include <string.h>
#include "curses.h"
#include "screen.h"

int screen_open(void)
{
    if (!initscr()) return 0;
    noecho();
    keypad(stdscr, (bool)TRUE);
    scrollok(stdscr, (bool)TRUE);
    return 1;
}

void screen_close(void)
{
    refresh();
    endwin();
    delscreen(SP);
}

/* Count physical lines since the last prompt. Leave room for both the
 * continuation message and the next prompt on the 24-line console. */
static int lines;

void screen_text(const char *text)
{
    int row, col;
    while (*text) {
        if (lines >= 22) {
            addstr("-- More --  Press a key");
            refresh();
            getch();
            erase();
            lines = 0;
        }
        getyx(stdscr, row, col);
        if (col == 79 || *text == '\n') ++lines;
        addch((chtype)(unsigned char)*text++);
    }
}

void screen_line(const char *text)
{
    screen_text(text);
    screen_text("\n");
}

/* An input line may exceed the display width. Keep the insertion point
 * visible and leave the last column free to avoid scrolling at row 24. */
int screen_read(const char *prompt, char *line, int capacity)
{
    int row, col, key, pos = 0, first = 0, n = 0;
    lines = 0;
    screen_text(prompt);
    getyx(stdscr, row, col);
    line[0] = 0;
    for (;;) {
        if (pos < first) first = pos;
        if (pos - first >= 79 - col) first = pos - (78 - col);
        move(row, col);
        clrtoeol();
        addnstr(line + first, 79 - col);
        move(row, col + pos - first);
        refresh();
        key = getch();
        if (key == ERR || (key == 26 && !n)) return 0;
        if (key == '\n' || key == '\r' || key == KEY_ENTER) break;
        screen_key(line, capacity, &pos, key == 27 ? 21 : key);
        n = strlen(line);
    }
    addch((chtype)'\n');
    return 1;
}

/* Apply a single editing key. Only mutations mark a form field dirty. */
int screen_key(char *line, int capacity, int *pos, int key)
{
    int n = strlen(line), i = *pos;
    if (key == KEY_LEFT && i) --*pos;
    else if (key == KEY_RIGHT && i < n) ++*pos;
    else if (key == KEY_HOME) *pos = 0;
    else if (key == KEY_END) *pos = n;
    else if (key == 21 && n) {
        line[0] = 0;
        *pos = 0;
        return 1;
    } else if ((key == 8 || key == 127 || key == KEY_BACKSPACE) && i) {
        memmove(line + i - 1, line + i, n - i + 1);
        --*pos;
        return 1;
    } else if (key >= 32 && key <= 255 && key != 127 && n < capacity - 1) {
        memmove(line + i + 1, line + i, n - i + 1);
        line[i] = key;
        ++*pos;
        return 1;
    }
    return 0;
}

/* Keep the requested topic at the top even near the end of the list. */
void screen_reference(const char **text, int count, int top)
{
    int key, i;
    scrollok(stdscr, (bool)FALSE);
    curs_set(0);
    for (;;) {
        erase();
        box(stdscr, (chtype)0, (chtype)0);
        mvaddstr(1, 2, "DBUNK   HELP      Command reference");
        mvhline(2, 1, ACS_HLINE, 78);
        for (i = 0; i < 18 && top + i < count; ++i) {
            const char *line = text[top + i];
            if (*line != ' ') attron(A_REVERSE);
            mvaddstr(3 + i, 3, line);
            attroff(A_REVERSE);
        }
        mvhline(21, 1, ACS_HLINE, 78);
        mvaddstr(22, 2, "Up/Down Scroll   PgUp/PgDn Page   Home/End First/Last   Esc Return");
        refresh();
        key = getch();
        if (key == 27 || key == 'q' || key == 'Q' || key == ERR) break;
        if (key == KEY_HOME) top = 0;
        if (key == KEY_END) top = count - 18;
        if (key == KEY_UP) --top;
        if (key == KEY_DOWN && top + 18 < count) ++top;
        if (key == KEY_PPAGE) top -= 18;
        if (key == KEY_NPAGE && top + 18 < count) top += 18;
        if (top < 0) top = 0;
    }
    erase();
    curs_set(1);
    scrollok(stdscr, (bool)TRUE);
}
