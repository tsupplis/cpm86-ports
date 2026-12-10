/* CP/M-86 VT52 console. Keep key encoding and terminal attributes out
 * of the editor. Flush a complete frame before waiting for a command. */
#include <cpm.h>
#include <regs.h>
#include <string.h>
#include <unistd.h>
#include "screen.h"

/* The system may use physical row 25 for its own status. Every view,
 * including Help, stays inside these 24 rows. */
enum { ROWS = 24, COLS = 80 };

/* Cache the inputs that determine every cell, including highlighted blanks.
 * A negative length marks a row whose contents are unknown. */
typedef struct {
    char text[COLS];
    int length;
    unsigned char attr, first, last;
} painted_row;

/* EXPANDED_KEYS reads console bytes and VT52 escape sequences. BIOS_KEYS
 * reads IBM PC scan codes. CONCURRENT_KEYS reads the active virtual console
 * with key expansion disabled by screenOpen and restored by screenClose. */
enum keyboard_mode { EXPANDED_KEYS, BIOS_KEYS, CONCURRENT_KEYS };
static enum keyboard_mode keyboard;
static painted_row painted[ROWS];
static int cursor_hidden, pending_key, output_error;
static char output[1024];
static unsigned used;
static const char *cursor_on = "\033m";
static const char *cursor_off = "\033n";

extern unsigned bdosver(void);

void screenInvalidate(void)
{
    int row;
    for (row = 0; row < ROWS; ++row)
        painted[row].length = -1;
}

static void flush(void)
{
    unsigned i;
    /* Normal CP/M console output can pull typeahead into BDOS while the
     * BIOS reader is waiting for it. All encoded VT52 output is 7-bit. */
    if (keyboard == BIOS_KEYS) {
        for (i = 0; i < used; ++i)
            bdos(6, output[i]);
    } else if (used && write(1, output, used) != (int)used)
        output_error = 1;
    used = 0;
}

static void emit(const char *text, unsigned length)
{
    if (used + length > sizeof(output))
        flush();
    memcpy(output + used, text, length);
    used += length;
}

/* VT52 direct cursor addressing encodes each zero-based coordinate plus 32. */
static void position(int row, int col)
{
    char seq[4];
    seq[0] = 27;
    seq[1] = 'Y';
    seq[2] = 32 + row;
    seq[3] = 32 + col;
    emit(seq, sizeof(seq));
}

void screenCursor(int row, int col)
{
    position(row, col);
    if (cursor_hidden) {
        emit(cursor_on, 2);
        cursor_hidden = 0;
    }
    flush();
    /* A short console write leaves the visible frame uncertain. Repaint
     * next time, starting in normal video in case a reverse span was cut. */
    if (output_error) {
        screenInvalidate();
        emit("\033q", 2);
        output_error = 0;
    }
}

int screenOpen(int *rows, int *cols)
{
    unsigned version = bdosver();
    unsigned family = (version >> 8) & 15;
    /* Concurrent consoles interpret the single-user cursor codes as text. */
    if (family == 4 || family == 6) {
        cursor_on = "\033e";
        cursor_off = "\033f";
        if ((version & 255) >= 0x30) {
            keyboard = CONCURRENT_KEYS;
            emit("\0336", 2);
        }
    } else if (family == 0) {
        keyboard = BIOS_KEYS;
    }
    /* EDIX positions each display row. Native auto-wrap would scroll the
     * screen when a full-width footer paints the bottom-right cell. */
    emit("\033w", 2);
    screenInvalidate();
    *rows = ROWS - 2;
    *cols = COLS;
    return 1;
}

void screenLine(int row, const char *text, int length, int attr, int first, int last)
{
    painted_row *previous = &painted[row];
    int i, reversed = 0, width;
    if (length > COLS)
        length = COLS;
    if (length == previous->length && attr == previous->attr &&
        first == previous->first && last == previous->last &&
        !memcmp(text, previous->text, length))
        return;
    memcpy(previous->text, text, length);
    previous->length = length;
    previous->attr = attr;
    previous->first = first;
    previous->last = last;

    /* Erase-to-end suffices for ordinary blanks. Selected trailing blanks
     * and a reverse-video status bar must be painted explicitly. */
    width = attr == 0x70 || last > length ? COLS : length;
    if (!cursor_hidden) {
        emit(cursor_off, 2);
        cursor_hidden = 1;
    }
    position(row, 0);
    for (i = 0; i < width; ++i) {
        char ch = i < length ? text[i] : ' ';
        int reverse = attr == 0x70 || (i >= first && i < last);
        if ((unsigned char)ch < 32 || (unsigned char)ch >= 127) {
            ch = '?';
            reverse = 1;
        }
        if (reverse != reversed)
            emit(reverse ? "\033p" : "\033q", 2);
        reversed = reverse;
        emit(&ch, 1);
    }
    if (reversed)
        emit("\033q", 2);
    if (width < COLS)
        emit("\033K", 2);
}

void screenClose(void)
{
    while (bdos(6, 255) & 255)
        ;
    /* Pair the raw-function-key and no-wrap settings from screenOpen
     * before handing the active virtual console back to the shell. */
    if (keyboard == CONCURRENT_KEYS)
        emit("\0337", 2);
    emit("\033v", 2);
    emit(cursor_on, 2);
    emit("\033E", 2);
    flush();
}

/* Concurrent XIOS encodes keypad and function keys as scan | 0x80.
 * BIOS reports the same scans in AH for extended keys. Keep keypad Delete
 * equivalent to the CP/M console's DEL byte (delete left). */
static int scanKey(int scan)
{
    switch (scan) {
    case 0x3b: return HELP_KEY;
    case 0x47: return HOME_KEY;
    case 0x48: return ARROW_UP;
    case 0x49: return PAGE_UP;
    case 0x4b: return ARROW_LEFT;
    case 0x4d: return ARROW_RIGHT;
    case 0x4f: return END_KEY;
    case 0x50: return ARROW_DOWN;
    case 0x51: return PAGE_DOWN;
    case 0x53: return BACKSPACE_KEY;
    }
    return 0;
}

/* Keep a byte read past a standalone Esc for the next command. Only the
 * expanded console needs lookahead: BIOS and raw XIOS identify keys directly. */
static int readKey(void)
{
    static union REGS regs;
    int c = pending_key;
    pending_key = 0;
    if (keyboard == BIOS_KEYS) {
        regs.x.ax = 0;
        int86(0x16, &regs, &regs);
        c = regs.h.al;
        if (!c)
            return scanKey(regs.h.ah);
    } else {
        while (!c)
            c = bdos(6, 255) & 255;
        if (keyboard == CONCURRENT_KEYS &&
            ((c >= 0xbb && c <= 0xc4) || (c >= 0xc7 && c <= 0xd3)))
            return scanKey(c & 127);
    }
    switch (c) {
    case CTRL_KEY('B'):
        return MARK_KEY;
    case CTRL_KEY('U'):
        return UNDO_KEY;
    case CTRL_KEY('A'):
        return SAVE_AS;
    case CTRL_KEY('D'):
        return FIND_FOLDED;
    case CTRL_KEY('E'):
        return DEL_KEY;
    case 10:
        return PAGE_DOWN;
    case CTRL_KEY('N'):
        return FIND_NEXT;
    case CTRL_KEY('P'):
        return FIND_PREV;
    case CTRL_KEY('T'):
        return REPLACE_FOLDED;
    case CTRL_KEY('Z'):
        return END_KEY;
    case 127:
        return BACKSPACE_KEY;
    case ESC_KEY:
        if (keyboard != EXPANDED_KEYS)
            return ESC_KEY;
        c = bdos(6, 255) & 255;
        switch (c) {
        case 'A':
            return ARROW_UP;
        case 'B':
            return ARROW_DOWN;
        case 'C':
            return ARROW_RIGHT;
        case 'D':
            return ARROW_LEFT;
        case 'H':
            return HOME_KEY;
        case 'I':
            return PAGE_UP;
        }
        /* An ordinary byte after a standalone Esc belongs to the next key. */
        pending_key = c;
        return ESC_KEY;
    }
    return c;
}

int editorReadKey(void)
{
    int key = readKey();
    return key == CTRL_KEY('G') ? HELP_KEY : key;
}

/* CP/M has no DOS country uppercase service. Preserve high bytes. */
void caseTable(unsigned char *table)
{
    int i;
    for (i = 0; i < 256; ++i)
        table[i] = i >= 'a' && i <= 'z' ? i - 'a' + 'A' : i;
}

/* BDOS delivers control bytes without Shift state. Translate prompt keys
 * separately because Ctrl-S saves and Ctrl-G opens help in the document. */
int editorReadSearchKey(void)
{
    int key = readKey();
    switch (key) {
    case CTRL_KEY('S'):
        return TOGGLE_CASE;
    case CTRL_KEY('G'):
    case CTRL_KEY('Q'):
        return ESC_KEY;
    case CTRL_KEY('L'):
        return HELP_KEY;
    }
    return key;
}
