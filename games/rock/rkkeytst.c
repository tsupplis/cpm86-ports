/* Checks the key decoder on the host, with a console that is typed ahead. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "host.h"
#include "keys.h"

static const unsigned char *typed;
static int concurrent, direct = -1;
static char sent[16];

int kbhit(void) { return *typed != 0; }
int getch(void) { return *typed++; }
int cputs(char *text) { strcat(sent, text); return 0; }
void conout_direct(int enabled) { direct = enabled; }
int host_concurrent(void) { return concurrent; }
int host_output_eats_keys(void) { return !concurrent; }

/* Every key of expected in turn, then no key. */
static void expect(const char *console, const char *expected)
{
    typed = (const unsigned char *)console;
    for (; *expected; ++expected)
        assert(keys_read() == (unsigned char)*expected);
    assert(keys_read() == 0);
}

int main(void)
{
    keys_open();
    assert(direct == 1 && !sent[0]);
    expect("", "");
    expect("aD ", "aD ");                       /* as typed */
    expect("\033A\033B\033C\033D", "wsda");     /* VT52 */
    expect("\033[A\033OB", "ws");               /* ANSI and application */
    expect("\003", "q");
    expect("\033q", "q");                       /* a lone ESC loses nothing */
    expect("\033\003", "q");
    expect("\033[x\033Oy", "xy");
    expect("\310x", "\310x");                   /* scan codes mean nothing here */
    keys_close();
    assert(direct == 0 && !sent[0]);

    concurrent = 1;
    keys_open();
    assert(direct == 0 && !strcmp(sent, "\0336"));
    expect("\310\320\313\315", "wsad");
    expect("\220x\310", "xw");                  /* an unknown scan code is skipped */
    keys_close();
    assert(!strcmp(sent, "\0336\0337"));
    puts("PASS key decoder");
    return 0;
}
