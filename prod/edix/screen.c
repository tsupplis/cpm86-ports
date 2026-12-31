/* CP/M-86 VT52 console. Keep key encoding and terminal attributes out
 * of the editor. Flush a complete frame before waiting for a command. */
#include <cpm.h>
#include <regs.h>
#include <string.h>
#include <unistd.h>
#include "edkeys.h"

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
static union REGS regs;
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

static void hideCursor(void)
{
    if (!cursor_hidden) {
        emit(cursor_off, 2);
        cursor_hidden = 1;
    }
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
        /* The keyboard process acts on Ctrl-C, S, Q, O and P unless this
         * process last used raw input. Painting a frame uses cooked output,
         * so a key typed meanwhile could end EDIX or stop its display.
         * Turn all of them off, then have disk errors returned to the
         * failed call instead of ending EDIX. Both settings belong to this
         * process and disappear with it. */
        bdos(109, 0x8e);
        bdos(45, 255);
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
    hideCursor();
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

/* VT52 ESC M deletes the cursor row and ESC L inserts a blank one. Each moves
 * every row below it, so delete first: the insertion then returns the footer
 * to its place. Keep the record of painted rows in step. */
void screenScroll(int first, int last, int count)
{
    painted_row *from = &painted[first];
    int size = count < 0 ? -count : count, kept = last - first + 1 - size, i;
    hideCursor();
    position(count > 0 ? first : first + kept, 0);
    for (i = 0; i < size; ++i)
        emit("\033M", 2);
    position(count > 0 ? first + kept : first, 0);
    for (i = 0; i < size; ++i)
        emit("\033L", 2);
    if (count > 0) {
        memmove(from, from + size, kept * sizeof(*from));
        from += kept;
    } else
        memmove(from + size, from, kept * sizeof(*from));
    memset(from, 0, size * sizeof(*from));
    while (size--)
        from++->attr = 7;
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

/* INT 16h/01h sets the zero flag (bit 6) while no key is ready. BDOS 6
 * with FEh reports the status of the other consoles. */
int screenKeyWaiting(void)
{
    if (pending_key)
        return 1;
    if (keyboard != BIOS_KEYS)
        return bdos(6, 254) & 255;
    regs.x.ax = 0x0100;
    return !(int86(0x16, &regs, &regs) & 0x40);
}

/* Keep a byte read past a standalone Esc for the next command. Only the
 * expanded console needs lookahead: BIOS and raw XIOS identify keys directly. */
int screenReadKey(void)
{
    int c = pending_key;
    pending_key = 0;
    if (keyboard == BIOS_KEYS) {
        regs.x.ax = 0;
        int86(0x16, &regs, &regs);
        c = regs.h.al;
        if (!c) {
            /* The BIOS reports Alt-B/F as extended keys. Ordinary b/f have
             * the same scans but a nonzero character byte. */
            if (regs.h.ah == 0x30)
                return WORD_LEFT;
            if (regs.h.ah == 0x21)
                return WORD_RIGHT;
            return editorScanKey(regs.h.ah);
        }
    } else {
        while (!c)
            c = bdos(6, 255) & 255;
        /* Both expanded and raw consoles send Alt-letter as lowercase
         * ASCII | 0x80. On the BIOS path these bytes remain literal text. */
        if (c == ('b' | 0x80))
            return WORD_LEFT;
        if (c == ('f' | 0x80))
            return WORD_RIGHT;
        /* Only the expanded console encodes the Delete key as ASCII DEL.
         * The raw console and BIOS have a distinct Delete scan code. */
        if (keyboard == EXPANDED_KEYS && c == 127)
            return DEL_KEY;
        if (keyboard == CONCURRENT_KEYS &&
            ((c >= 0xbb && c <= 0xc4) || (c >= 0xc7 && c <= 0xd3)))
            return editorScanKey(c & 127);
    }
    if (c == ESC_KEY && keyboard == EXPANDED_KEYS) {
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
