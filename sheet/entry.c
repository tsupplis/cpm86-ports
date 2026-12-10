#include <string.h>
#include <ctype.h>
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
        if (c == K_ENTER || c == K_LINEFEED)
            return 1;
        if (c == K_ESCAPE)
            return 0;
        if (c == K_LEFT && pos)
            pos--;
        else if (c == K_RIGHT && pos < len)
            pos++;
        else if (c == K_BACKSPACE || c == K_DEL_BYTE || c == K_DELETE) {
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
    int id;
    const char *name, *label, *hint;
} menu[] = {{CMD_GOTO, "goto", "Go to", "Select a cell by address"},
            {CMD_SAVE, "save", "Save", "Write a SYLK worksheet"},
            {CMD_LOAD, "load", "Load", "Open a saved worksheet"},
            {CMD_CLEAR, "clear", "Clear", "Erase the selected cell"},
            {CMD_QUIT, "quit", "Quit", "Leave the worksheet"},
            {CMD_ROW, "insrow", "Row+", "Insert a row above"},
            {CMD_COL, "inscol", "Col+", "Insert a column to the left"},
            {CMD_RANGE, "range", "Range", "Mark a block of cells"},
            {CMD_VIEW, "view", "View", "Sheet display"}};
#define MENU_SIZE (sizeof(menu) / sizeof(menu[0]))

static int typed_command(char *arg, int first)
{
    static const struct {
        const char *name;
        int id;
    } extra[] = {{"s", CMD_SAVE},        {"l", CMD_LOAD},    {"help", CMD_HELP},
                 {"quit!", CMD_DISCARD}, {"left", CMD_LEFT}, {"right", CMD_RIGHT},
                 {"width", CMD_WIDTH}, {"freeze", CMD_FREEZE}, {"split", CMD_SPLIT},
                 {"pane", CMD_PANE}, {"sync", CMD_SYNC}, {"up", CMD_UP},         {"down", CMD_DOWN}};
    char text[76], *p = text;
    unsigned i;
    text[0] = first;
    text[1] = 0;
    if (!edit(text, 75, "/"))
        return CMD_CANCEL;
    while (*p && *p != ' ') {
        *p = tolower(*p);
        p++;
    }
    if (*p) {
        *p++ = 0;
        while (*p == ' ')
            p++;
    }
    strcpy(arg, p);
    for (i = 0; i < MENU_SIZE; i++)
        if (!strcmp(text, menu[i].name))
            return menu[i].id;
    for (i = 0; i < sizeof(extra) / sizeof(extra[0]); i++)
        if (!strcmp(text, extra[i].name))
            return extra[i].id;
    return CMD_UNKNOWN;
}

int command(char *arg, const char *filename, int dirty)
{
    int i, choice = 0, c;
    arg[0] = 0;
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
        {
            int available = 75;
            for (i = 0; i < MENU_SIZE; ++i)
                available -= strlen(menu[i].label) + 2;
            for (i = 0; i < available && menu[choice].hint[i]; ++i)
                cputc(menu[choice].hint[i]);
        }
        c = read_key();
        if (c == K_ESCAPE)
            return 0;
        if (c == K_LEFT)
            choice = (choice + MENU_SIZE - 1) % MENU_SIZE;
        else if (c == K_RIGHT)
            choice = (choice + 1) % MENU_SIZE;
        else if (c == K_ENTER || c == K_LINEFEED)
            break;
        else if (c >= 32 && c < K_DEL_BYTE) {
            return typed_command(arg, c);
        }
    }
    c = menu[choice].id;
    if (c == CMD_VIEW) {
        footer(22, "VIEW   Width, Freeze, Split, Pane, Sync");
        footer(23, "W width   F freeze   S split   P switch pane   L link scrolling   Esc cancel");
        c = read_key();
        if (c >= 'A' && c <= 'Z')
            c = tolower(c);
        if (c == 'p')
            return CMD_PANE;
        if (c == 'w')
            return edit(arg, 8, "Width (4-75 or all N): ") ? CMD_WIDTH : CMD_CANCEL;
        if (c == 'f')
            return edit(arg, 3, "Freeze here (Enter) or off: ") ? CMD_FREEZE : CMD_CANCEL;
        if (c == 's')
            return edit(arg, 3, "Split (h/v/off): ") ? CMD_SPLIT : CMD_CANCEL;
        if (c == 'l')
            return edit(arg, 3, "Linked scrolling (on/off): ") ? CMD_SYNC : CMD_CANCEL;
        return CMD_CANCEL;
    }
    if (c == CMD_GOTO || c == CMD_SAVE || c == CMD_LOAD) {
        if (c == CMD_SAVE)
            strcpy(arg, filename);
        footer(22, "COMMAND   Enter accept   Esc cancel");
        if (!edit(arg, c == CMD_GOTO ? 4 : 15,
                  c == CMD_GOTO   ? "Go to: "
                  : c == CMD_SAVE ? "Save as: "
                                  : "Load: "))
            return CMD_CANCEL;
    }
    if (c == CMD_QUIT && dirty) {
        footer(22, "Unsaved changes");
        footer(23, "Quit and discard edits?  Y/N");
        c = read_key();
        return c == 'y' || c == 'Y' ? CMD_DISCARD : CMD_CANCEL;
    }
    return c;
}
