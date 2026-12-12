/* All interaction uses the current BDOS console, including virtual consoles.
 * BDOS 6 delivers Ctrl-C to the pager without rebooting a single-user OS. */
#include <stdio.h>
#include <ctype.h>
#include <cpm.h>
#include "sweep.h"

int console_key(void)
{
    int c;
    fflush(stdout);
    do {
        c = bdos(6, 255);
    } while (!c);
    return c;
}

int console_line(const char *prompt, char *out, int capacity)
{
    int c, n = 0, overflow = 0;
    printf("%s", prompt);
    for (;;) {
        c = console_key();
        if (c == 27 || c == 3) {
            putchar('\n');
            return 0;
        }
        if (c == 13 || c == 10)
            break;
        if (c == 8 || c == 127) {
            if (overflow)
                --overflow;
            else if (n)
                --n;
            else
                continue;
            printf("\b \b");
        } else if (c >= 32 && c < 127) {
            if (n < capacity - 1)
                out[n++] = toupper(c);
            else
                ++overflow;
            putchar(c);
        }
    }
    putchar('\n');
    out[n] = 0;
    if (overflow)
        puts("Input too long");
    return n && !overflow;
}

int console_yes(const char *prompt)
{
    int c;
    printf("%s [Y/N] ", prompt);
    c = console_key();
    puts(toupper(c) == 'Y' ? "Y" : "N");
    return toupper(c) == 'Y';
}

void text_output(const char *path, int command)
{
    FILE *f = fopen(path, "r");
    int c, key, lines = 0, page = 22, record = 0;
    long remaining;
    if (!f) {
        puts("Cannot open file");
        return;
    }
    remaining = disk_length(path);
    if (remaining < 0)
        puts("Cannot read length");
    while (remaining-- > 0 && (c = getc(f)) != EOF && c != 26) {
        if (command == 'V') {
            if (c != '\r')
                putchar(c);
            if (c == '\n' && ++lines == page) {
                printf("-- More: Space line, Enter page, Q stop -- ");
                key = console_key();
                putchar('\n');
                if (key == 3 || key == 27 || toupper(key) == 'Q')
                    break;
                page = key == ' ' ? 1 : 22;
                lines = 0;
            }
        } else {
            /* Aztec getc returns the original bytes. BDOS list and punch
             * take each byte verbatim, including both halves of a CRLF. */
            bdos(command == 'P' ? 5 : 4, c);
        }
        /* WASH permits aborting long output. Poll after each disk record
         * so even a stream with no newlines can be stopped. Consume the key
         * here to keep it from becoming the next file command. */
        if (++record == 128) {
            record = 0;
            if (bdos(6, 255))
                break;
        }
    }
    if (ferror(f))
        puts("Read error");
    fclose(f);
    putchar('\n');
}
