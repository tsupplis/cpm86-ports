/* PDCurses */

#include <curspriv.h>

/*man-start**************************************************************

printw
------

### Synopsis

    int printw(const char *fmt, ...);
    int wprintw(WINDOW *win, const char *fmt, ...);
    int mvprintw(int y, int x, const char *fmt, ...);
    int mvwprintw(WINDOW *win, int y, int x, const char *fmt,...);
    int vwprintw(WINDOW *win, const char *fmt, va_list varglist);
    int vw_printw(WINDOW *win, const char *fmt, va_list varglist);

### Description

   The printw() functions add a formatted string to the window at the
   current or specified cursor position. The format strings are the same
   as used in the standard C library's printf(). (printw() can be used
   as a drop-in replacement for printf().)

   The duplication between vwprintw() and vw_printw() is for historic
   reasons. In PDCurses, they're the same.

### Return Value

   All functions return the number of characters printed, or ERR on
   error.

### Portability

   Function              | X/Open | ncurses | NetBSD
   :---------------------|:------:|:-------:|:------:
   printw                |    Y   |    Y    |   Y
   wprintw               |    Y   |    Y    |   Y
   mvprintw              |    Y   |    Y    |   Y
   mvwprintw             |    Y   |    Y    |   Y
   vwprintw              |    Y   |    Y    |   Y
   vw_printw             |    Y   |    Y    |   Y

**man-end****************************************************************/

#include <stdlib.h>

/* link unit */

int vwprintw(WINDOW *win, const char *fmt, va_list args)
{
    char local[128], *buf = local;
    int len, result;
    va_list first;

    PDC_LOG(("vwprintw() - called\n"));

    /* Aztec passes va_list as a stack pointer. Keep the original argument
       position for a second formatting pass when the local buffer fills. */
#ifdef __CPM86__
    first = args;
#else
    va_copy(first, args);
#endif
    len = vsnprintf(local, sizeof(local), fmt, first);
    va_end(first);
    if (len < 0)
        return ERR;

    if ((size_t)len >= sizeof(local))
    {
        size_t size = (size_t)len + 1;
        buf = malloc(size);
        if (!buf)
            return ERR;
        if (vsnprintf(buf, size, fmt, args) != len)
        {
            free(buf);
            return ERR;
        }
    }

    result = waddstr(win, buf);
    if (buf != local)
        free(buf);
    return result == ERR ? ERR : len;
}

/* link unit */

int printw(const char *fmt, ...)
{
    va_list args;
    int retval;

    PDC_LOG(("printw() - called\n"));

    va_start(args, fmt);
    retval = vwprintw(stdscr, fmt, args);
    va_end(args);

    return retval;
}

/* link unit */

int wprintw(WINDOW *win, const char *fmt, ...)
{
    va_list args;
    int retval;

    PDC_LOG(("wprintw() - called\n"));

    va_start(args, fmt);
    retval = vwprintw(win, fmt, args);
    va_end(args);

    return retval;
}

/* link unit */

int mvprintw(int y, int x, const char *fmt, ...)
{
    va_list args;
    int retval;

    PDC_LOG(("mvprintw() - called\n"));

    if (move(y, x) == ERR)
        return ERR;

    va_start(args, fmt);
    retval = vwprintw(stdscr, fmt, args);
    va_end(args);

    return retval;
}

/* link unit */

int mvwprintw(WINDOW *win, int y, int x, const char *fmt, ...)
{
    va_list args;
    int retval;

    PDC_LOG(("mvwprintw() - called\n"));

    if (wmove(win, y, x) == ERR)
        return ERR;

    va_start(args, fmt);
    retval = vwprintw(win, fmt, args);
    va_end(args);

    return retval;
}

/* link unit */

int vw_printw(WINDOW *win, const char *fmt, va_list varglist)
{
    PDC_LOG(("vw_printw() - called\n"));

    return vwprintw(win, fmt, varglist);
}
