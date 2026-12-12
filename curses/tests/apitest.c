/* Public domain. Public API regressions for the 16-bit CP/M build. */
#include <curses.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) return __LINE__; } while (0)

static int startup(void)
{
    void *block[64];
    int count = 0;

    /* Leave room for SCREEN and some rows, but too little for three screens. */
    while (count < 64 && (block[count] = malloc(1024)) != NULL)
        count++;
    CHECK(count > 3 && count < 64);
    free(block[--count]);
    free(block[--count]);
    CHECK(initscr() == NULL && SP == NULL && stdscr == NULL && curscr == NULL);
    while (count)
        free(block[--count]);
    CHECK(initscr() != NULL);
    return 0;
}

static int windows(void)
{
    WINDOW *parent, *child, *clone, *saved;
    FILE *file;
    CHECK(!newwin(1, 1, -1, 0) && !newwin(1, 1, 0, -1));
    CHECK(!newwin(1, 32767, 0, 1));
    parent = newwin(4, 8, 2, 2);
    CHECK(parent && wresize(parent, LINES, COLS) == ERR);
    child = derwin(parent, 2, 3, 1, 1);
    CHECK(child && waddstr(child, "ab") == OK);
    clone = dupwin(child);
    CHECK(clone && !wgetparent(clone) && !is_subwin(clone));
    file = fopen("B:PDCWIN.TMP", "wb");
    CHECK(file);
    CHECK(putwin(child, file) == OK);
    CHECK(fclose(file) == 0);
    CHECK(delwin(child) == OK && delwin(parent) == OK);
    file = fopen("B:PDCWIN.TMP", "rb");
    CHECK(file);
    saved = getwin(file);
    fclose(file);
    remove("B:PDCWIN.TMP");
    CHECK(saved && !wgetparent(saved) && !is_subwin(saved));
    CHECK((mvwinch(saved, 0, 1) & A_CHARTEXT) == 'b');
    CHECK((mvwinch(clone, 0, 0) & A_CHARTEXT) == 'a');
    CHECK(delwin(saved) == OK && delwin(clone) == OK);
    return 0;
}

static int pads(void)
{
    WINDOW *pad, *section, *copy;
    CHECK(!newpad(1, 16385) && !newpad(0, 8));
    pad = newpad(LINES + 4, 8);
    CHECK(pad);
    section = subpad(pad, 2, 4, LINES, 2);
    CHECK(section && is_pad(section));
    CHECK(waddstr(section, "abcd") == OK);
    CHECK(pnoutrefresh(section, 0, 4, 1, 1, 1, 3) == ERR);
    CHECK(pnoutrefresh(section, 2, 0, 1, 1, 1, 3) == ERR);
    CHECK(pnoutrefresh(section, 0, 2, 1, 1, 1, 4) == OK);
    CHECK((mvwinch(curscr, 1, 1) & A_CHARTEXT) == 'c');
    copy = dupwin(section);
    CHECK(copy && is_pad(copy) && !wgetparent(copy));
    CHECK(delwin(section) == OK && delwin(pad) == OK);
    CHECK(wnoutrefresh(copy) == OK);
    CHECK((mvwinch(curscr, 1, 2) & A_CHARTEXT) == 'd');
    CHECK(delwin(copy) == OK);
    return 0;
}

static int formatted(void)
{
    static char line[601];
    int y, x;
    memset(line, 'a', 600);
    CHECK(mvprintw(0, 0, "%s%d", line, 42) == 602);
    getyx(stdscr, y, x);
    CHECK(y * COLS + x == 602);
    CHECK((mvinch(601 / COLS, 601 % COLS) & A_CHARTEXT) == '2');
    return 0;
}

int main(void)
{
    int error = startup();
    if (!error) error = windows();
    if (!error) error = pads();
    if (!error) error = formatted();
    if (SP)
    {
        endwin();
        delscreen(SP);
    }
    if (error)
        printf("PDCurses API failure at line %d\n", error);
    else
        puts("PDCurses API passed");
    return error != 0;
}
