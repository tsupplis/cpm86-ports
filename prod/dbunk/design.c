/* Each declaration edits a private schema row. Only the shell creates
 * the file, after the entire definition has been accepted. */
#include <stdio.h>
#include <string.h>
#include "curses.h"
#include "screen.h"

#define ROWS 14

static void declaration(char *line, const dbf_field_t *f)
{
    if (f->type == 'N')
        sprintf(line, "%s N %d %d", f->name, (int)f->width, (int)f->decimals);
    else if (f->type == 'C')
        sprintf(line, "%s C %d", f->name, (int)f->width);
    else sprintf(line, "%s %c", f->name, f->type);
}

static void paint(const char *path, schema_t *s, int row)
{
    char text[80];
    int top = row / ROWS * ROWS, i;
    erase();
    box(stdscr, (chtype)0, (chtype)0);
    sprintf(text, " DBUNK   CREATE    %-16s   Fields %d    %d / 4000 bytes",
            path, s->count, s->width);
    mvaddstr(1, 1, text);
    mvaddstr(2, 3, "No.   Name          Type       Width    Decimals");
    mvhline(3, 1, ACS_HLINE, 78);
    for (i = top; i < top + ROWS && i <= s->count; ++i) {
        if (i == s->count) strcpy(text, "  +   New field");
        else {
            dbf_field_t *f = &s->fields[i];
            sprintf(text, "%3d   %-10s    %c          %3d      %3d", i+1,
                    f->name, f->type, (int)f->width, (int)f->decimals);
        }
        if (i == row) attron(A_REVERSE);
        mvaddstr(4 + i - top, 3, text);
        attroff(A_REVERSE);
    }
    mvhline(18, 1, ACS_HLINE, 78);
    mvaddstr(19, 2, "Examples   NAME C 30     COST N 9 2     DUE D     PAID L");
    mvaddstr(20, 2, "Field> ");
    mvaddstr(22, 2, "Enter Accept   Up/Down Select   Ctrl-D Delete   Ctrl-W Create   Esc Cancel");
}

int screen_create(const char *path, schema_t *s)
{
    char line[60], copy[60];
    int row = 0, pos, key, save = 0, changed;
    const char *why;
    scrollok(stdscr, (bool)FALSE);
    for (;;) {
        paint(path, s, row);
        line[0] = 0;
        if (row < s->count) declaration(line, &s->fields[row]);
        pos = strlen(line);
        changed = 0;
        for (;;) {
            mvhline(20, 9, (chtype)' ', 60);
            mvaddstr(20, 9, line);
            move(20, 9 + pos);
            refresh();
            key = getch();
            if (key == ERR || key == 27) goto done;
            if (key == 4 && row < s->count) {
                s->width -= s->fields[row].width;
                --s->count;
                if (row < s->count)
                    memmove(s->fields + row, s->fields + row + 1,
                            (s->count - row) * sizeof(dbf_field_t));
                break;
            }
            if (key != KEY_UP && key != KEY_DOWN && key != 23 &&
                key != '\n' && key != '\r' && key != KEY_ENTER) {
                if (screen_key(line, sizeof(line), &pos, key)) changed = 1;
                continue;
            }
            if (equal_word(line, "CANCEL")) goto done;
            if (changed && *line) {
                strcpy(copy, line);
                why = schema_set(s, row, copy);
                if (why) {
                    mvhline(21, 2, (chtype)' ', 75);
                    mvaddstr(21, 2, why);
                    continue;
                }
            }
            if (key == KEY_UP) { if (row) --row; }
            else if (key == KEY_DOWN) { if (row < s->count) ++row; }
            else if (key == 23 || (row == s->count && !*line)) {
                if (!s->count) {
                    mvaddstr(21, 2, "? Define a field first");
                    continue;
                }
                save = 1;
                goto done;
            } else if (row < s->count) ++row;
            break;
        }
    }
done:
    erase();
    scrollok(stdscr, (bool)TRUE);
    return save;
}
