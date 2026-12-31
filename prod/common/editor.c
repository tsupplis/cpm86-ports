/* Single-line input shared by entries, search and file prompts. A caller
 * edits scratch storage so Esc never requires restoring document text. */
#include <string.h>
#include "conio.h"
#include "keys.h"
#include "paint.h"
#include "editor.h"

static void prompt(const char *label)
{
    gotoxy(INPUT_ROW, 0);
    clreol();
    cputs((char *)label);
}

int confirm(const char *question)
{
    int key;
    prompt(question);
    cputs("  Y/N ");
    key = read_key();
    return key == 'y' || key == 'Y';
}

static void refresh(const char *text, int start, int pos)
{
    gotoxy(INPUT_ROW, start + pos);
    clreol();
    cputs((char *)text + pos);
}

/* Capacity is a byte count. The prompts and their fields fit before
 * column 80, avoiding the terminal's bottom-right scroll behaviour. */
int edit_line(const char *label, char *text, int capacity)
{
    int length = strlen(text), pos = length, start = strlen(label);
    int key;
    prompt(label);
    cputs(text);
    for (;;) {
        gotoxy(INPUT_ROW, start + pos);
        key = read_key();
        switch (key) {
        case K_ESCAPE:
            return 0;
        case K_ENTER:
            return 1;
        case K_LEFT:
            if (pos)
                --pos;
            break;
        case K_RIGHT:
            if (pos < length)
                ++pos;
            break;
        case K_HOME:
            pos = 0;
            break;
        case K_END:
            pos = length;
            break;
        case K_BACKSPACE:
        case K_DEL_BYTE:
        case K_DELETE:
            if (key != K_DELETE) {
                if (!pos)
                    break;
                --pos;
            }
            if (pos < length) {
                memmove(text + pos, text + pos + 1, length - pos);
                --length;
                refresh(text, start, pos);
            }
            break;
        default:
            if (key < 32 || key > 126)
                break;
            if (length == capacity) {
                cputs("\007");
                break;
            }
            memmove(text + pos + 1, text + pos, length - pos + 1);
            text[pos] = key;
            ++length;
            refresh(text, start, pos);
            ++pos;
            break;
        }
    }
}
