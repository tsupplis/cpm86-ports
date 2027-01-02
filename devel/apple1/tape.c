#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include "tape.h"
#include "bus.h"

#define LINE_SIZE 256
#define END_OF_TEXT 26          /* CP/M pads text files with ^Z. */
#define HEX_DIGITS "0123456789ABCDEFabcdef"

static FILE *file;
static char line[LINE_SIZE];
static char *next = line;
static unsigned address;        /* Where the next byte goes. */

static unsigned hex_number(char **text)
{
    unsigned value = 0;
    int ch;

    while (isxdigit(ch = toupper(**text))) {
        value = (value << 4) | (isdigit(ch) ? ch - '0' : ch - 'A' + 10);
        ++*text;
    }
    return value;
}

/* Store a line of bytes. Returns 0 when it is text. */
static int store_bytes(void)
{
    char *text = line;
    char *colon = line + strspn(line, HEX_DIGITS);

    if (*colon != ':' || colon[1 + strspn(colon + 1, " \t\r\n" HEX_DIGITS)])
        return 0;
    if (colon != line)
        address = hex_number(&text);
    for (text++; *text; )
        if (isxdigit(*text))
            bus_write(address++, hex_number(&text) & 0xff);
        else
            text++;
    return 1;
}

int tape_open(const char *name)
{
    file = fopen(name, "r");
    return file != 0;
}

int tape_key(void)
{
    int ch;

    for (;;) {
        ch = *next;
        if (ch == END_OF_TEXT)
            return -1;
        if (ch) {
            next++;
            ch &= 0x7f;         /* WordStar sets bit 7 in some letters. */
            if (ch == '\r')
                continue;
            return ch == '\n' ? '\r' : ch;
        }
        do {
            next = line;
            if (!fgets(line, LINE_SIZE, file)) {
                line[0] = END_OF_TEXT;
                break;
            }
        } while (store_bytes());
    }
}

void tape_close(void)
{
    fclose(file);
}
