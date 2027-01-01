#include <string.h>
#include "trkmsg.h"

static const struct msg_area *area;
static int used;                        /* rows */
static int unread;                      /* lines shown since the player last read */
static int hurried;                     /* the player does not want to wait */
static char pending[MSG_COLUMNS + 1];   /* the line being put together */
static int length;

void msg_open(const struct msg_area *where)
{
    area = where;
    used = unread = hurried = length = 0;
}

void msg_read(void)
{
    unread = hurried = 0;
}

/* The pending line joins the messages. */
static void push(void)
{
    if (used == area->rows) {
        if (unread && !hurried)
            hurried = !area->more();
        area->clear();
        used = unread = 0;
    }
    pending[length] = 0;
    area->row(used++, pending);
    length = 0;
    unread++;
}

void msg_flush(void)
{
    if (length)
        push();
}

/* The pending line is full: its last word starts the next line. */
static void wrap(void)
{
    char rest[MSG_COLUMNS + 1];
    int cut = length;

    while (cut && pending[cut - 1] != ' ')
        cut--;
    if (!cut)
        cut = length;
    memcpy(rest, pending + cut, length - cut);
    rest[length - cut] = 0;
    length = cut;
    push();
    strcpy(pending, rest);
    length = strlen(rest);
}

void msg_say(char *s)
{
    for (; *s; s++) {
        if (*s == '\n')
            msg_flush();
        else if (*s == ' ' && (!length || length == area->columns))
            msg_flush();                /* the blank is the end of a full line */
        else {
            if (length == area->columns)
                wrap();
            pending[length++] = *s;
        }
    }
}
