/* Public domain. Public API regressions for the 16-bit CP/M build. */
#include <curses.h>
#include <cpm.h>
#include <regs.h>
#include <x86.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) return __LINE__; } while (0)

static int startup(void)
{
    void *block[64];
    int count = 0;

    CHECK(sizeof(chtype) == 2);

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
    file = fopen("B:PDCWIN.TMP", "w");
    CHECK(file);
    CHECK(putwin(child, file) == OK);
    CHECK(fclose(file) == 0);
    CHECK(delwin(child) == OK && delwin(parent) == OK);
    file = fopen("B:PDCWIN.TMP", "r");
    CHECK(file);
    saved = getwin(file);
    fclose(file);
    remove("B:PDCWIN.TMP");
    CHECK(saved && !wgetparent(saved) && !is_subwin(saved));
    CHECK((mvwinch(saved, 0, 1) & A_CHARTEXT) == 'b');
    CHECK((mvwinch(clone, 0, 0) & A_CHARTEXT) == 'a');
    CHECK(delwin(saved) == OK && delwin(clone) == OK);
    CHECK(mvaddstr(3, 5, "old") == OK && wnoutrefresh(stdscr) == OK);
    CHECK(scr_dump("B:PDCSCR.TMP") == OK);
    CHECK(mvaddstr(3, 5, "new") == OK && wnoutrefresh(stdscr) == OK);
    CHECK(scr_restore("B:PDCSCR.TMP") == OK);
    CHECK((mvwinch(curscr, 3, 5) & A_CHARTEXT) == 'o');
    remove("B:PDCSCR.TMP");
    return 0;
}

static int pads(void)
{
    WINDOW *pad, *section, *copy;
    CHECK(!newpad(1, 32767) && !newpad(0, 8));
    pad = newpad(LINES + 4, 8);
    CHECK(pad);
    /* A regular subwindow refreshes at absolute screen coordinates. */
    CHECK(!subwin(pad, 2, 4, LINES, 2));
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

static int same_windows(WINDOW *a, WINDOW *b)
{
    int y, x;

    for (y = 0; y < a->_maxy; y++)
    {
        for (x = 0; x < a->_maxx; x++)
            if (a->_y[y][x] != b->_y[y][x])
                return 0;
        if (a->_firstch[y] != b->_firstch[y] || a->_lastch[y] != b->_lastch[y])
            return 0;
    }
    return a->_curx == b->_curx && a->_cury == b->_cury;
}

/* A string gives the cells, change marks and cursor of its characters. */
static int strings(void)
{
    static const char *text[] = {
        "ab", "two words", "exactly 12 c", "longer than one line", "a\tb\nc\rd",
        "x\177y\001z\bw", "\260\304\377 \262", "1\n2\n3\n4\n5 scrolls", ""
    };
    static const chtype attrs[] = { A_NORMAL, A_REVERSE, A_BOLD | A_ALTCHARSET };
    static const chtype backs[] = { ' ', '.', '#' | A_REVERSE };
    WINDOW *whole = newwin(4, 12, 1, 1), *single = newwin(4, 12, 1, 1);
    int i, j, k, n, limit;

    CHECK(whole && single);
    scrollok(whole, TRUE);
    scrollok(single, TRUE);
    for (i = 0; i < 9; i++)
        for (j = 0; j < 9; j++)
            for (limit = -1; limit < 8; limit += 4)
            {
                wattrset(whole, attrs[j % 3]);
                wattrset(single, attrs[j % 3]);
                wbkgdset(whole, backs[j / 3]);
                wbkgdset(single, backs[j / 3]);
                wmove(whole, i % 4, j);
                wmove(single, i % 4, j);
                untouchwin(whole);
                untouchwin(single);
                if (j & 1)
                {
                    /* Column 5 has changed already. */
                    whole->_firstch[i % 4] = whole->_lastch[i % 4] = 5;
                    single->_firstch[i % 4] = single->_lastch[i % 4] = 5;
                }
                n = strlen(text[i]);
                if (limit >= 0 && limit < n)
                    n = limit;
                CHECK(waddnstr(whole, text[i], limit) == OK);
                for (k = 0; k < n; k++)
                    CHECK(waddch(single, (chtype)(unsigned char)text[i][k]) == OK);
                CHECK(same_windows(whole, single));
            }
    CHECK(waddstr(NULL, "a") == ERR && waddstr(whole, NULL) == ERR);
    CHECK(delwin(whole) == OK && delwin(single) == OK);
    return 0;
}

/* A new background replaces the old one's attributes in text already there. */
static int background(void)
{
    WINDOW *win = newwin(1, 4, 0, 0);

    CHECK(win && waddch(win, 'a') == OK && waddch(win, 'b' | A_BOLD) == OK);
    CHECK(wbkgd(win, COLOR_PAIR(1) | A_REVERSE | ' ') == OK);
    CHECK(mvwinch(win, 0, 0) == ('a' | A_REVERSE));
    CHECK(mvwinch(win, 0, 1) == ('b' | A_BOLD | A_REVERSE));
    CHECK(mvwinch(win, 0, 3) == (' ' | A_REVERSE));
    wattron(win, A_UNDERLINE);
    CHECK(mvwaddch(win, 0, 2, 'c') == OK);
    (void) wbkgd(win, '.');
    CHECK(mvwinch(win, 0, 0) == 'a' && mvwinch(win, 0, 1) == ('b' | A_BOLD));
    CHECK(mvwinch(win, 0, 2) == ('c' | A_UNDERLINE) && mvwinch(win, 0, 3) == '.');
    return delwin(win) == OK ? 0 : __LINE__;
}

/* Soft labels take the last row, and only until their screen is deleted. */
static int labels(void)
{
    int rows = LINES;

    endwin();
    delscreen(SP);
    CHECK(slk_init(9) == ERR && slk_init(0) == OK);
    CHECK(initscr() != NULL && LINES == rows - 1);
    CHECK(slk_set(1, "One", 0) == OK && slk_set(8, "Last", 0) == OK);
    CHECK(slk_set(9, "None", 0) == ERR);
    CHECK(!strcmp(slk_label(1), "One") && slk_refresh() == OK);
    CHECK(mvwinch(curscr, rows - 1, 0) == ('O' | A_REVERSE));
    CHECK(slk_clear() == OK && slk_refresh() == OK);
    CHECK((mvwinch(curscr, rows - 1, 0) & A_CHARTEXT) == ' ');
    CHECK(slk_restore() == OK && slk_refresh() == OK);
    CHECK((mvwinch(curscr, rows - 1, 0) & A_CHARTEXT) == 'O');
    endwin();
    delscreen(SP);
    CHECK(initscr() != NULL && LINES == rows);
    return 0;
}

static WINDOW *reserved_top, *reserved_bottom;

static int reserve(WINDOW *win, int columns)
{
    if (reserved_top)
        reserved_bottom = win;
    else
        reserved_top = win;
    return OK;
}

/* One line reserved at the top and one at the bottom surround stdscr. */
static int reserved(void)
{
    int rows = LINES;

    endwin();
    delscreen(SP);
    CHECK(ripoffline(1, reserve) == OK && ripoffline(-1, reserve) == OK);
    CHECK(initscr() != NULL);
    CHECK(LINES == rows - 2 && getbegy(stdscr) == 1);
    CHECK(reserved_top && getbegy(reserved_top) == 0);
    CHECK(reserved_bottom && getbegy(reserved_bottom) == rows - 1);
    return 0;
}

/* A full repaint. test.py counts the characters between the marks. */
static int repaint(void)
{
    clear();
    mvaddstr(3, 5, "two words");
    mvaddch(23, 79, '#');
    refresh();
    puts("REPAINT");
    CHECK(clearok(stdscr, TRUE) == OK && refresh() == OK);
    puts("REPAINTED");
    return 0;
}

/* CDOS 3.2 does not advance the BIOS timer. On Concurrent, align the
   check to a change in the OS seconds field so the old half-second
   delay and the requested 1.5-second delay are distinguishable. */
static int timing(void)
{
    static union REGS regs;
    unsigned char tod[5];
    unsigned start, elapsed;
    int second, i;

    regs.x.cx = 12;
    sysint(0xe0, &regs, &regs);
    if (regs.h.ah & 5)
    {
        bdos(155, (int)tod);
        second = tod[4];
        for (i = 0; i < 128 && tod[4] == second; i++)
        {
            bdos(141, 1);
            bdos(155, (int)tod);
        }
        CHECK(tod[4] != second);
        second = tod[4];
        napms(1500);
        bdos(155, (int)tod);
        CHECK(tod[4] != second);
    }
    else
    {
        start = peekw(0x6c, 0x40);
        napms(1000);
        elapsed = (unsigned)peekw(0x6c, 0x40) - start;
        CHECK(elapsed >= 18 && elapsed <= 20);
    }
    return 0;
}

int main(void)
{
    int error = startup();
    if (!error) error = windows();
    if (!error) error = pads();
    if (!error) error = formatted();
    if (!error) error = strings();
    if (!error) error = background();
    if (!error) error = labels();
    if (!error) error = repaint();
    if (!error) error = reserved();
    if (!error)
    {
        puts("PDCurses timing check");
        error = timing();
    }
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
