/* Test-only console for redirected emu2 sessions. Preserve CR as the
 * command separator and flush prompts before blocking for more input. */
#include <stdio.h>
#include "screen.h"

int screen_open(void) { return 1; }
void screen_close(void) { fflush(stdout); }
void screen_text(const char *text) { fputs(text, stdout); }
void screen_line(const char *text) { puts(text); }

int screen_read(const char *prompt, char *line, int capacity)
{
    int c, n, overflow;
    /* Aztec getchar() loses long console lines under emu2. BDOS 1
     * echoes each byte. End that line before printing any results.
     * The script protocol is ASCII: emu2 returns FF on a closed pipe. */
    do {
        screen_text(prompt);
        fflush(stdout);
        n = overflow = 0;
        for (;;) {
            c = bdos(1, 0) & 0xff;
            if (c == 26 || c == 255) return 0;
            if (c == '\r' || c == '\n') break;
            if (n < capacity - 1) line[n++] = c;
            else overflow = 1;
        }
        putchar('\n');
        if (overflow) screen_line("? Input line too long");
    } while (overflow);
    line[n] = 0;
    return 1;
}

/* Full-screen actions require a real keyboard and display. */
int screen_browse(table_t *t)
{
    (void)t;
    return DBF_TYPE;
}

int screen_edit(table_t *t, int field)
{
    (void)t;
    (void)field;
    return DBF_TYPE;
}

int screen_append(table_t *t)
{
    (void)t;
    return DBF_TYPE;
}

int screen_create(const char *path, schema_t *s)
{
    char line[256];
    const char *why;
    (void)path;
    while (screen_read("Field> ", line, sizeof(line))) {
        if (!*line) return 1;
        if (equal_word(line, "CANCEL")) return 0;
        why = schema_set(s, s->count, line);
        if (why) screen_line(why);
    }
    return -1;
}

void screen_reference(const char **text, int count, int top)
{
    while (top < count) screen_line(text[top++]);
}
