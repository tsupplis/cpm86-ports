#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "conio.h"
#include "sheet.h"
#include "keys.h"
#include "screen.h"
#include "entry.h"
#include "clip.h"

/* Of 24 lines, four hold the headings, active entry, status and prompt. */
#define VIEW_ROWS 20

static int row, col, dirty;
static int marking, anchor_r, anchor_c, view_left;
static char filename[16];

static int page_top(void)
{
    int top = row / VIEW_ROWS * VIEW_ROWS;
    return top > ROWS - VIEW_ROWS ? ROWS - VIEW_ROWS : top;
}

static int page_left(void)
{
    if (col < view_left || col >= view_left + 6) {
        view_left = col / 6 * 6;
        if (view_left > COLS - 6)
            view_left = COLS - 6;
    }
    return view_left;
}

static void draw_cell(int r, int c)
{
    char field[80], part[16];
    Cell cell;
    cell_get(r, c, &cell);
    if (cell.kind == NUMBER || cell.kind == FORMULA) {
        if (cell.state == READY)
            sprintf(field, "%.7g", cell.value);
        else
            strcpy(field, cell.state == CIRCLE ? "#CYCLE" : "#ERROR");
    } else
        strcpy(field, cell.text);
    field[10] = 0;
    sprintf(part, cell.kind == LABEL ? " %-10s" : " %10s", field);
    if (r == row && c == col)
        cputs(SELECTED);
    else if (marking && r >= (row < anchor_r ? row : anchor_r) &&
             r <= (row > anchor_r ? row : anchor_r) &&
             c >= (col < anchor_c ? col : anchor_c) && c <= (col > anchor_c ? col : anchor_c))
        cputs("\033b@\033cC");
    cputs(part);
    if (marking || (r == row && c == col))
        cputs(NORMAL);
}

static void grid(void)
{
    int r, c, top = page_top(), left = page_left();
    char part[16];
    clrscr();
    cputs(HEADER);
    cputs("    ");
    for (c = left; c < COLS && c < left + 6; c++) {
        sprintf(part, "     %c     ", 'A' + c);
        cputs(part);
    }
    for (r = top; r < top + VIEW_ROWS; r++) {
        gotoxy(1 + r - top, 0);
        cputs(HEADER);
        sprintf(part, "%3d ", r + 1);
        cputs(part);
        cputs(NORMAL);
        for (c = left; c < COLS && c < left + 6; c++)
            draw_cell(r, c);
    }
}

static int go(char *s)
{
    int c = toupper(*s++) - 'A', r = 0;
    if (c < 0 || c >= COLS || !isdigit(*s))
        return 0;
    while (isdigit(*s)) {
        r = r * 10 + (*s++ - '0');
        if (r > ROWS)
            return 0;
    }
    if (*s || r < 1)
        return 0;
    row = r - 1;
    col = c;
    return 1;
}

/* Return true when the whole viewport needs repainting. */
static int move_cursor(int ch)
{
    int oldrow, oldcol, top, left;
    oldrow = row;
    oldcol = col;
    top = page_top();
    left = page_left();
    if (ch == K_UP && row)
        row--;
    if (ch == K_DOWN && row < ROWS - 1)
        row++;
    if (ch == K_LEFT && col)
        col--;
    if (ch == K_RIGHT && col < COLS - 1)
        col++;
    if (ch == K_HOME)
        col = left;
    if (ch == K_END)
        col = left + 5;
    if (ch == K_PGUP)
        row = row < VIEW_ROWS ? 0 : row - VIEW_ROWS;
    if (ch == K_PGDN)
        row = row + VIEW_ROWS >= ROWS ? ROWS - 1 : row + VIEW_ROWS;
    if (marking || page_top() != top || page_left() != left)
        return 1;
    else {
        gotoxy(1 + oldrow - top, 4 + 11 * (oldcol - left));
        draw_cell(oldrow, oldcol);
        gotoxy(1 + row - top, 4 + 11 * (col - left));
        draw_cell(row, col);
    }
    return 0;
}

int main(int argc, char **argv)
{
    char line[128], *arg, *s;
    const char *message = "";
    int ch, redraw = 1, editing;
    char info[80], original[TEXTLEN + 2];
    Cell cell;
    if (!cells_open()) {
        puts("SHEET requires its reserved EXTRA group");
        return 1;
    }
    if (argc > 1) {
        if (strlen(argv[1]) >= sizeof(filename))
            return 1;
        strcpy(filename, argv[1]);
        message = load_sheet(filename);
        if (message) {
            puts(message);
            return 1;
        }
    }
    keys_open();
    for (;;) {
        if (redraw)
            grid();
        redraw = 0;
        cell_get(row, col, &cell);
        sprintf(info, "%c%d  %s%s", 'A' + col, row + 1, cell.kind == FORMULA ? "=" : "",
                cell.text);
        footer(21, info);
        footer(22, message && *message
                       ? message
                       : "Arrows move   Enter edit   Ctrl-B range   Ctrl-V paste   / commands");
        if (marking) {
            sprintf(info, "Range %c%d:%c%d   Ctrl-C copy   Ctrl-X cut   Esc cancel",
                    'A' + anchor_c, anchor_r + 1, 'A' + col, row + 1);
            footer(23, info);
        } else
            footer(23, "Ready");
        ch = read_key();
        message = "";
        if (ch == K_IGNORE) continue;
        if (ch == 2 || (ch == 27 && marking)) {
            marking = !marking;
            anchor_r = row;
            anchor_c = col;
            redraw = 1;
            continue;
        }
        if (ch == 3 || ch == 24 || ch == 22) {
            if (ch == 22)
                message = clip_paste(row, col);
            else {
                int r = marking ? anchor_r : row, c = marking ? anchor_c : col;
                message = clip_take(r < row ? r : row, c < col ? c : col, r > row ? r : row,
                                    c > col ? c : col, ch == 24);
            }
            if (!message) {
                if (ch != 3) {
                    dirty = 1;
                    recalc();
                }
                message = ch == 3 ? "Copied" : ch == 24 ? "Cut" : "Pasted";
                marking = 0;
                redraw = 1;
            }
            continue;
        }
        if (ch >= K_UP && ch <= K_PGDN) {
            if (move_cursor(ch))
                redraw = 1;
            continue;
        }
        if (marking) {
            marking = 0;
            redraw = 1;
        }
        if (ch == 8 || ch == K_DELETE) {
            if (cell.kind != BLANK) {
                cell.kind = BLANK;
                cell.text[0] = 0;
                cell_put(row, col, &cell);
                recalc();
                dirty = 1;
                redraw = 1;
            }
            continue;
        }
        editing = (ch == 13);
        if (ch == '/') {
            if (!command(line, filename, dirty))
                continue;
        } else {
            if (editing) {
                strcpy(line, cell.kind == FORMULA ? "=" : cell.kind == LABEL ? "'" : "");
                strcat(line, cell.text);
            } else if (ch >= 32 && ch < 256 && ch != 127) {
                line[0] = ch;
                line[1] = 0;
            } else
                continue;
            strcpy(original, line);
            footer(22, "EDIT   Left/Right move   Enter accept   Esc cancel");
            if (!edit(line, TEXTLEN + 1, "Edit: "))
                continue;
            if (editing && !strcmp(original, line))
                continue;
        }
        memset(&cell, 0, sizeof(cell));
        if (ch == '/') {
            redraw = 1;
            arg = line + 1;
            while (*arg && *arg != ' ') {
                *arg = tolower(*arg);
                arg++;
            }
            if (*arg) {
                *arg++ = 0;
                while (*arg == ' ')
                    arg++;
            }
            s = line + 1;
            if (!strcmp(s, "quit!") || (!dirty && !strcmp(s, "quit")))
                break;
            if (!strcmp(s, "quit"))
                message = "Save first or use /quit! to discard changes";
            else if (!strcmp(s, "range")) {
                marking = 1; anchor_r = row; anchor_c = col;
            } else if (!strcmp(s, "insrow") || !strcmp(s, "inscol")) {
                int columns = !strcmp(s, "inscol");
                message = insert_axis(columns ? col : row, columns);
                if (!message) {
                    dirty = 1;
                    recalc();
                }
            } else if (!strcmp(s, "goto")) {
                if (!go(arg))
                    message = "Use /goto A1 through Z255";
            } else if (!strcmp(s, "left")) {
                if (col)
                    col--;
            } else if (!strcmp(s, "right")) {
                if (col < COLS - 1)
                    col++;
            } else if (!strcmp(s, "up")) {
                if (row)
                    row--;
            } else if (!strcmp(s, "down")) {
                if (row < ROWS - 1)
                    row++;
            } else if (!strcmp(s, "load") || !strcmp(s, "l")) {
                if (dirty)
                    message = "Save first, or quit and discard changes";
                else if (!*arg || strlen(arg) >= sizeof(filename))
                    message = "Use /load FILE.SLK";
                else if (!(message = load_sheet(arg))) {
                    strcpy(filename, arg);
                    row = col = 0;
                    message = "Loaded";
                }
            } else if (!strcmp(s, "save") || !strcmp(s, "s")) {
                if (!*arg)
                    arg = filename;
                if (!*arg || strlen(arg) >= sizeof(filename))
                    message = "Use /save FILE.SLK";
                else if (!(message = save_sheet(arg))) {
                    if (arg != filename)
                        strcpy(filename, arg);
                    dirty = 0;
                    message = "Saved";
                }
            } else if (!strcmp(s, "clear")) {
                cell.kind = BLANK;
                cell.text[0] = 0;
            } else
                message =
                    !strcmp(s, "help")
                        ? "Arrows move   Enter edit   Ctrl-B range   Ctrl-V paste   / commands"
                        : "Unknown command. Press / to choose.";
            if (strcmp(s, "clear"))
                continue;
        } else {
            s = line;
            if (!*s)
                cell.kind = BLANK;
            else if (*s == '=') {
                cell.kind = FORMULA;
                s++;
            } else if (*s == '\'') {
                cell.kind = LABEL;
                s++;
            } else
                cell.kind = number(s, &cell.value) ? NUMBER : LABEL;
            if (strlen(s) > TEXTLEN) {
                message = "Cell entry exceeds 70 characters";
                continue;
            }
            strcpy(cell.text, s);
        }
        cell.state = READY;
        if (!cell_put(row, col, &cell))
            message = "Worksheet full";
        else {
            dirty = 1;
            recalc();
            redraw = 1;
        }
    }
    clip_close();
    keys_close();
    cputs("\r\n");
    return 0;
}
