/* Checks the message area on the host, with an area of 10 columns and 2
 * rows that writes down what it is asked to show. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "trkmsg.h"

static char events[200];
static int patient = 1;

static void row(int number, char *text)
{
    sprintf(events + strlen(events), "%d[%s]", number, text);
}

static void clear(void) { strcat(events, "C"); }
static int more(void) { strcat(events, "M"); return patient; }

static const struct msg_area area = { 10, 2, row, clear, more };

static void expect(char *text, char *expected)
{
    events[0] = 0;
    msg_say(text);
    if (strcmp(events, expected)) {
        printf("FAIL said \"%s\": %s, expected %s\n", text, events, expected);
        assert(0);
    }
}

int main(void)
{
    msg_open(&area);
    expect("one\n", "0[one]");
    expect("\n\n", "");                         /* no empty line */
    expect("part", "");                         /* waits for its end */
    expect("ly\n", "1[partly]");
    expect("x\n", "MC0[x]");                    /* full and unread */
    msg_read();
    expect("y\n", "1[y]");
    msg_read();
    expect("z\n", "C0[z]");                    /* full and read: no wait */

    msg_open(&area);
    expect("aaaa bbbb cccc\n", "0[aaaa bbbb ]1[cccc]");     /* the word moves on */
    msg_open(&area);
    expect("aaaaa bbbb cc\n", "0[aaaaa bbbb]1[cc]");        /* a full line keeps its last word */
    msg_open(&area);
    expect("abcdefghijklm\n", "0[abcdefghij]1[klm]");       /* a word longer than the line */
    msg_open(&area);
    expect("  lead\n", "0[lead]");                          /* no blank starts a line */

    msg_open(&area);
    patient = 0;                                /* the player leaves the wait */
    expect("1\n2\n3\n4\n5\n", "0[1]1[2]MC0[3]1[4]C0[5]");
    msg_read();                                 /* and waits again after a prompt */
    expect("6\n7\n8\n", "1[6]MC0[7]1[8]");
    expect("9\n", "C0[9]");

    msg_open(&area);
    expect("open", "");
    events[0] = 0;
    msg_flush();
    assert(!strcmp(events, "0[open]"));
    puts("PASS trek messages");
    return 0;
}
