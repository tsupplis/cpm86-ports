#include <string.h>
#include "conio.h"
#include "keys.h"
#include "screen.h"
#include "entry.h"

void footer(int y, const char *s)
{
    gotoxy(y, 0);
    clreol();
    cputs((char *)s);
}

/* Line 24 is shared by the picker and both editors. */
int edit(char *line, int limit, const char *prompt)
{
    int len = strlen(line), pos = len, c, start = strlen(prompt);
    footer(23, prompt);
    cputs(line);
    for (;;) {
        c = read_key();
        if (c == 13 || c == 10)
            return 1;
        if (c == 27)
            return 0;
        if (c == K_LEFT && pos)
            pos--;
        else if (c == K_RIGHT && pos < len)
            pos++;
        else if (c == 8 || c == 127 || c == K_DELETE) {
            if (c != K_DELETE) {
                if (!pos)
                    continue;
                pos--;
            }
            if (pos == len)
                continue;
            memmove(line + pos, line + pos + 1, len - pos);
            len--;
            gotoxy(23, start + pos);
            cputs(line + pos);
            cputs(" ");
        } else if (c >= 32 && c < 256) {
            if (len == limit) {
                footer(22, "Entry is full   Backspace to shorten   Esc cancel");
                gotoxy(23, start + pos);
                continue;
            }
            memmove(line + pos + 1, line + pos, len - pos + 1);
            line[pos++] = c;
            len++;
            cputs(line + pos - 1);
        } else
            continue;
        gotoxy(23, start + pos);
    }
}

static const struct {
    const char *name, *label, *hint;
} menu[] = {{"goto", "Go to", "Select a cell by address"},
            {"save", "Save", "Write a SYLK worksheet"},
            {"load", "Load", "Open a saved worksheet"},
            {"clear", "Clear", "Erase the selected cell"},
            {"quit", "Quit", "Leave the worksheet"},
            {"insrow", "Row+", "Insert a row above"},
            {"inscol", "Col+", "Insert a column to the left"},
            {"range", "Range", "Mark a block of cells"}};
#define MENU_SIZE (sizeof(menu) / sizeof(menu[0]))

int command(char *line, const char *filename, int dirty)
{
    int i, choice = 0, c;
    for (;;) {
        footer(22, "COMMAND   Left/Right choose   Enter select   Esc cancel");
        footer(23, "/ ");
        for (i = 0; i < MENU_SIZE; i++) {
            if (i == choice)
                cputs(SELECTED);
            cputs(" ");
            cputs((char *)menu[i].label);
            cputs(" ");
            if (i == choice)
                cputs(NORMAL);
        }
        cputs("  ");
        cputs((char *)menu[choice].hint);
        c = read_key();
        if (c == 27)
            return 0;
        if (c == K_LEFT)
            choice = (choice + MENU_SIZE - 1) % MENU_SIZE;
        else if (c == K_RIGHT)
            choice = (choice + 1) % MENU_SIZE;
        else if (c == 13 || c == 10)
            break;
        else if (c >= 32 && c < 127) {
            line[0] = '/';
            line[1] = c;
            line[2] = 0;
            return edit(line + 1, 75, "/");
        }
    }
    strcpy(line, "/");
    strcat(line, menu[choice].name);
    if (choice <= 2) {
        char *arg = line + strlen(line);
        *arg++ = ' ';
        *arg = 0;
        if (choice == 1)
            strcpy(arg, filename);
        footer(22, "COMMAND   Enter accept   Esc cancel");
        return edit(arg, choice == 0 ? 4 : 15,
                    choice == 0   ? "Go to: "
                    : choice == 1 ? "Save as: "
                                  : "Load: ");
    }
    if (choice == 4 && dirty) {
        footer(22, "Unsaved changes");
        footer(23, "Quit and discard edits?  Y/N");
        c = read_key();
        if (c != 'y' && c != 'Y')
            return 0;
        strcpy(line, "/quit!");
    }
    return 1;
}
