/* Kilo -- A very simple editor in less than 1-kilo lines of code (as counted
 *         by "cloc"). Does not depend on libcurses, directly emits VT100
 *         escapes on the terminal.
 *
 * -----------------------------------------------------------------------
 *
 * Copyright (C) 2016 Salvatore Sanfilippo <antirez at gmail dot com>
 *
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *
 *  *  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 *
 *  *  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#define KILO_VERSION "0.0.1"

#ifdef __linux__
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <errno.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include <unistd.h>
#include "fsave.h"

#define STDIN_FILENO 0
#define STDOUT_FILENO 1

/* Text and its VT52 display projection are committed together. */
#define MAX_ROW 32766
typedef struct erow {
    int size, rsize;
    char *chars, *render;
} erow;

struct editorConfig {
    int cx,cy;  /* Source byte and document row; numrows is the editable EOF line. */
    int rowoff;     /* Offset of row displayed. */
    int toppart;     /* Wrapped part of the first displayed file row. */
    int screenrows; /* Number of rows that we can show */
    int screencols; /* Number of cols that we can show */
    int numrows;    /* Number of rows */
    int rowcap;     /* Allocated capacity of the row array */
    int rawmode;    /* Is terminal raw mode enabled? */
    erow *row;      /* Rows */
    int dirty;      /* File modified but not saved. */
    char *filename; /* Currently open filename */
    char statusmsg[80];
    int matchrow, matchstart, matchend; /* Rendered half-open range during Find. */
    file_stamp saved;
};

static struct editorConfig E;

enum KEY_ACTION{
        KEY_NULL = 0,       /* NULL */
        CTRL_C = 3,         /* Ctrl-c */
        CTRL_D = 4,         /* Ctrl-d */
        CTRL_F = 6,         /* Ctrl-f */
        CTRL_H = 8,         /* Ctrl-h */
        TAB = 9,            /* Tab */
        CTRL_L = 12,        /* Ctrl+l */
        ENTER = 13,         /* Enter */
        CTRL_Q = 17,        /* Ctrl-q */
        CTRL_S = 19,        /* Ctrl-s */
        CTRL_U = 21,        /* Ctrl-u */
        ESC = 27,           /* Escape */
        BACKSPACE =  127,   /* Backspace */
        /* The following are just soft codes, not really reported by the
         * terminal directly. */
        ARROW_LEFT = 1000,
        ARROW_RIGHT,
        ARROW_UP,
        ARROW_DOWN,
        DEL_KEY,
        HOME_KEY,
        END_KEY,
        PAGE_UP,
        PAGE_DOWN
};

void editorSetStatusMessage(const char *fmt, ...);

/* ======================= Portability helpers ============================== */

/* Aztec C's library has no memmove(), snprintf() or vsnprintf(). */

void *memmove(void *s1, const void *s2, unsigned int n) {
    char *d = (char *)s1;
    const char *s = (const char *)s2;

    if (d < s) {
        while (n--) *d++ = *s++;
    } else {
        d += n;
        s += n;
        while (n--) *--d = *--s;
    }
    return s1;
}

/* Minimal vsnprintf: supports %d, %s, %c and %% with an optional
 * ".precision" (for %s). Always null terminates when size > 0. Returns the
 * length the full output would have had. */
int vsnprintf(char *buf, unsigned int size, const char *fmt, va_list ap) {
    unsigned int n = 0;
    int prec, v, neg, len, i;
    char tmp[8];
    char *s;
    char c;

#define PUTC(ch) do { if (n+1 < size) buf[n] = (ch); n++; } while (0)

    while ((c = *fmt++) != '\0') {
        if (c != '%') {
            PUTC(c);
            continue;
        }
        prec = -1;
        c = *fmt++;
        if (c == '.') {
            prec = 0;
            while ((c = *fmt++) >= '0' && c <= '9')
                prec = prec*10 + (c-'0');
        }
        switch (c) {
        case 'd':
            v = va_arg(ap,int);
            neg = v < 0;
            len = 0;
            do {
                i = v % 10;
                tmp[len++] = '0' + (i < 0 ? -i : i);
                v /= 10;
            } while (v);
            if (neg) PUTC('-');
            while (len) PUTC(tmp[--len]);
            break;
        case 's':
            s = va_arg(ap,char *);
            if (s == NULL) s = "(null)";
            for (i = 0; s[i] && (prec < 0 || i < prec); i++) PUTC(s[i]);
            break;
        case 'c':
            PUTC(va_arg(ap,int));
            break;
        case '%':
            PUTC('%');
            break;
        case '\0':
            fmt--;
            break;
        default:
            PUTC('%');
            PUTC(c);
            break;
        }
    }
    if (size) buf[n < size ? n : size-1] = '\0';
    return n;
}

int snprintf(char *buf, unsigned int size, const char *fmt, ...) {
    va_list ap;
    int r;

    va_start(ap,fmt);
    r = vsnprintf(buf,size,fmt,ap);
    va_end(ap);
    return r;
}

/* ======================= Low level terminal handling ====================== */

void disableRawMode(int fd) {
}

/* Keyboard input through BDOS function 6 (direct console I/O, DL=0xFF):
 * returns 0 when no key is pending and does not interpret ^C/^S/^Q. After a
 * key arrives, anything else already pending is drained into a small
 * lookahead buffer, so a multi byte sequence (ESC + letter) can be told
 * apart from a lone ESC without any timing. */
#define GETCH_BUFLEN 64

int bdos();

static unsigned char getch_buffer[GETCH_BUFLEN];
static int getch_off = 0, getch_size = 0;

/* Called on quit: discard the lookahead buffer and every key still waiting
 * in the console, so nothing leaks to the CCP command line; then ESC m
 * enables the cursor and ESC E clears the screen and homes the cursor.
 * Octal escapes: "\x1bE" would parse as one hex escape. */
void editorAtExit(void) {
    getch_off = 0;
    getch_size = 0;
    while (bdos(6,0xFF) & 255)
        ;
    write(STDOUT_FILENO,"\033m\033E",4);
}

/* Raw mode: 1960 magic shit. */
int enableRawMode(int fd) {

    return 0;
}

/* Return 1 if a key is already waiting in the lookahead buffer. */
static int getchPending(void) {
    return getch_size > 0;
}

/* Blocking read of one byte (0..255). */
static int getch(void) {
    int c, d, s;

    if (getch_size == 0) {
        getch_off = 0;
        while (!(c = bdos(6,0xFF) & 255))
            ;
        s = 0;
        while (s < GETCH_BUFLEN && (d = bdos(6,0xFF) & 255))
            getch_buffer[s++] = d;
        getch_size = s;
        return c;
    }
    c = getch_buffer[getch_off++];
    getch_size--;
    return c;
}

/* Read a key from the terminal. The CP/M-86 console sends:
 *   ESC A/B/C/D = up/down/right/left, ESC H = Home, ESC I = PgUp,
 *   a bare LF (Ctrl-J) = PgDn, a bare Ctrl-Z = End. */
int editorReadKey(int fd) {
    int c, seq;

    c = getch();
    if (c == ESC) {
        if (!getchPending()) return ESC;
        seq = getch();
        switch(seq) {
        case 'A': return ARROW_UP;
        case 'B': return ARROW_DOWN;
        case 'C': return ARROW_RIGHT;
        case 'D': return ARROW_LEFT;
        case 'H': return HOME_KEY;
        case 'I': return PAGE_UP;
        }
        return ESC;
    }
    if (c == 10) return PAGE_DOWN;
    if (c == 26) return END_KEY;
    return c;
}

/* Try to get the number of columns in the current terminal. If the ioctl()
 * call fails the function will try to query the terminal itself.
 * Returns 0 on success, -1 on error. */
int getWindowSize(int ifd, int ofd, int *rows, int *cols) {

    *rows=24;
    *cols=80;
    return 0;
}

/* Preserve this port's VT52 tab stops. The byte cursor and horizontal
 * viewport use different units; only drawing and Find need the projection. */
static int charWidth(int col, int c) {
    return c == TAB ? 8 - (((unsigned)col + 1) & 7) : 1;
}

static int displayColumn(const erow *row, int byte) {
    int i, col = 0;
    for (i = 0; i < byte; ++i)
        col += charWidth(col,row->chars[i]);
    return col;
}

/* Called on a private row. Both source and rendered offsets must fit a
 * signed 16-bit int, with one additional byte for each terminator. */
static int editorRenderRow(erow *row) {
    int i, width, col = 0;
    for (i = 0; i < row->size; ++i) {
        width = charWidth(col,row->chars[i]);
        if (width > MAX_ROW-col) return 0;
        col += width;
    }
    row->render = malloc(col+1);
    if (!row->render) return 0;
    row->rsize = col;
    col = 0;
    for (i = 0; i < row->size; ++i) {
        if (row->chars[i] == TAB) {
            width = charWidth(col,TAB);
            memset(row->render+col,' ',width);
            col += width;
        } else {
            row->render[col++] = row->chars[i];
        }
    }
    row->render[col] = '\0';
    return 1;
}

static void editorFreeRow(erow *row) {
    free(row->render);
    free(row->chars);
}

int editorInsertRow(int at, char *s, size_t len) {
    erow fresh, *rows;
    long capacity;

    if (at < 0 || at > E.numrows || len > MAX_ROW) return 0;
    fresh.size = len;
    fresh.chars = malloc(len+1);
    if (!fresh.chars) return 0;
    memcpy(fresh.chars,s,len);
    fresh.chars[len] = '\0';
    if (!editorRenderRow(&fresh)) {
        free(fresh.chars);
        return 0;
    }
    if (E.numrows == E.rowcap) {
        capacity = ((long)E.rowcap+64)*sizeof(erow);
        rows = capacity <= 32767L ? realloc(E.row,(size_t)capacity) : NULL;
        if (!rows) {
            editorFreeRow(&fresh);
            return 0;
        }
        E.row = rows;
        E.rowcap += 64;
    }
    memmove(E.row+at+1,E.row+at,sizeof(erow)*(E.numrows-at));
    E.row[at] = fresh;
    E.numrows++;
    return 1;
}

/* Replace a byte range. The old row (and any source aliased by text)
 * stays live until the prospective row is complete. */
static int editRow(erow *row, int at, int remove, const char *text, int len) {
    erow fresh;
    long size = (long)row->size-remove+len;
    if (size > MAX_ROW) return 0;
    fresh.size = (int)size;
    fresh.chars = malloc(fresh.size+1);
    if (!fresh.chars) return 0;
    memcpy(fresh.chars,row->chars,at);
    memcpy(fresh.chars+at,text,len);
    memcpy(fresh.chars+at+len,row->chars+at+remove,row->size-at-remove+1);
    if (!editorRenderRow(&fresh)) {
        free(fresh.chars);
        return 0;
    }
    editorFreeRow(row);
    *row = fresh;
    return 1;
}

static void editRefused(void) {
    editorSetStatusMessage("Edit refused: line too long or insufficient memory");
}

typedef struct {
    int x, y;
} position;

typedef struct {
    position first, last;
} selection;

static int marking;
static position anchor;
static char *clipboard;

static selection selected(void) {
    selection s;
    s.first.x = s.last.x = E.cx;
    s.first.y = s.last.y = E.cy;
    if (marking) {
        if (anchor.y < E.cy || (anchor.y == E.cy && anchor.x < E.cx))
            s.first = anchor;
        else
            s.last = anchor;
    }
    return s;
}

static int nonempty(selection *s) {
    return s->first.x != s->last.x || s->first.y != s->last.y;
}

/* Construct only the changed lines. Existing rows and clipboard remain
 * owned by the editor until every replacement allocation succeeds. */
static int replaceRange(selection *s, const char *text) {
    int a = s->first.y, b = s->last.y, prefix = s->first.x;
    int tail = b < E.numrows ? E.row[b].size - s->last.x : 0;
    int after = b < E.numrows ? b+1 : b;
    int i, made = 0, cursorx = prefix, cursory = a;
    long parts = 1, total;
    const char *p, *nl;
    erow *rows, *r;

    for (p=text; *p; ++p) if (*p=='\n') ++parts;
    if (b == E.numrows && (p==text ? !prefix : p[-1]=='\n')) --parts;
    total = a + parts + (E.numrows-after);
    if (total * sizeof(erow) > 32767L) return 0;
    rows = malloc((unsigned)(total ? total : 1)*sizeof(erow));
    if (!rows) return 0;
    p = text;
    while (made < parts) {
        int n, suffix;
        long len;
        nl = strchr(p,'\n');
        n = nl ? nl-p : strlen(p);
        suffix = nl ? 0 : tail;
        len = (long)prefix+n+suffix;
        r = &rows[a+made];
        if (len>MAX_ROW || !(r->chars=malloc((int)len+1))) goto fail;
        if (prefix) memcpy(r->chars,E.row[a].chars,prefix);
        memcpy(r->chars+prefix,p,n);
        if (suffix) memcpy(r->chars+prefix+n,E.row[b].chars+s->last.x,suffix);
        r->size = (int)len;
        r->chars[r->size] = 0;
        if (!editorRenderRow(r)) { free(r->chars); goto fail; }
        ++made;
        if (!nl) { cursorx=prefix+n; break; }
        p=nl+1;
        prefix=cursorx=0;
        ++cursory;
    }
    if (a) memcpy(rows,E.row,a*sizeof(erow));
    if (after<E.numrows) memcpy(rows+a+made,E.row+after,(E.numrows-after)*sizeof(erow));
    for (i=a; i<after; ++i) editorFreeRow(&E.row[i]);
    free(E.row);
    E.row=rows;
    E.numrows=E.rowcap=(int)total;
    E.cx=cursorx; E.cy=cursory; E.dirty=1; marking=0;
    return 1;
fail:
    while (made) editorFreeRow(&rows[a+ --made]);
    free(rows);
    return 0;
}

static void copyRange(selection *s, int cut) {
    long size = 0;
    char *fresh, *out;
    int y, start, end;
    if (!nonempty(s)) {
        editorSetStatusMessage("Select text with Ctrl-B and arrows");
        return;
    }
    for (y=s->first.y; y<=s->last.y && y<E.numrows; ++y) {
        start = y==s->first.y ? s->first.x : 0;
        end = y==s->last.y ? s->last.x : E.row[y].size;
        size += end-start+(y<s->last.y);
    }
    if (size>32766L || !(fresh=malloc((int)size+1))) { editRefused(); return; }
    out=fresh;
    for (y=s->first.y; y<=s->last.y && y<E.numrows; ++y) {
        start = y==s->first.y ? s->first.x : 0;
        end = y==s->last.y ? s->last.x : E.row[y].size;
        memcpy(out,E.row[y].chars+start,end-start);
        out+=end-start;
        if (y<s->last.y) *out++='\n';
    }
    *out=0;
    if (cut && !replaceRange(s,"")) { free(fresh); editRefused(); return; }
    free(clipboard); clipboard=fresh; marking=0;
    editorSetStatusMessage(cut ? "Cut" : "Copied");
}

void editorInsertChar(int c) {
    char ch = c;
    int ok;
    if (E.cy == E.numrows)
        ok = editorInsertRow(E.cy,&ch,1);
    else
        ok = editRow(&E.row[E.cy],E.cx,0,&ch,1);
    if (!ok) {
        editRefused();
        return;
    }
    E.cx++;
    E.dirty = 1;
}

void editorInsertNewline(void) {
    erow *row;
    if (E.cx == 0) {
        if (!editorInsertRow(E.cy,"",0)) {
            editRefused();
            return;
        }
    } else {
        row = &E.row[E.cy];
        if (!editorInsertRow(E.cy+1,row->chars+E.cx,row->size-E.cx)) {
            editRefused();
            return;
        }
        /* The row directory can move; shortening a prefix needs no allocation. */
        row = &E.row[E.cy];
        row->size = E.cx;
        row->chars[E.cx] = '\0';
        row->rsize = displayColumn(row,E.cx);
        row->render[row->rsize] = '\0';
    }
    E.cy++;
    E.cx = 0;
    E.dirty = 1;
}

void editorDelChar(void) {
    erow *row, *previous;
    int join;
    if (E.cy == E.numrows) return;
    row = &E.row[E.cy];
    if (E.cx) {
        if (!editRow(row,E.cx-1,1,"",0)) {
            editRefused();
            return;
        }
        E.cx--;
    } else {
        if (E.cy == 0) return;
        previous = row-1;
        join = previous->size;
        if (!editRow(previous,join,0,row->chars,row->size)) {
            editRefused();
            return;
        }
        editorFreeRow(row);
        --E.numrows;
        memmove(row,row+1,(E.numrows-E.cy)*sizeof(erow));
        E.cx = join;
        --E.cy;
    }
    E.dirty = 1;
}

#define CPM_EOF 0x1a /* Ctrl-Z: CP/M text end-of-file marker */

/* -1 is logical EOF, -2 rejects the load. Count raw bytes before stripping
 * line endings; after Ctrl-Z, only the saved-file fingerprint needs them. */
static int editorReadLine(char **lineptr, size_t *n, FILE *fp, int *ended) {
    int c;
    size_t len = 0, capacity;
    char *p;

    if (*ended) return -1;
    if (*lineptr == NULL) {
        *n = 128;
        *lineptr = malloc(*n);
        if (*lineptr == NULL) return -2;
    }
    while ((c = getc(fp)) != EOF && c != CPM_EOF && c != 0) {
        if (len+2 > *n) {
            if (*n >= 32767U) return -2;
            capacity = *n > 16383U ? 32767U : *n*2;
            p = realloc(*lineptr,capacity);
            if (p == NULL) return -2;
            *lineptr = p;
            *n = capacity;
        }
        (*lineptr)[len++] = c;
        if (c == '\n') break;
    }
    if (ferror(fp) || c == 0) return -2;
    fs_count(&E.saved,*lineptr,len);
    if (c == EOF || c == CPM_EOF) {
        *ended = 1;
        if (c == CPM_EOF) {
            fs_count(&E.saved,"\032",1);
            if (!fs_count_rest(&E.saved,fp)) return -2;
        }
    }
    if (len == 0) return -1;
    (*lineptr)[len] = '\0';
    return len;
}

/* Return 0 for a complete load/new file and -1 for failure. */
int editorOpen(char *filename) {
    FILE *fp;
    size_t fnlen;
    char *line = NULL;
    size_t linecap = 0;
    int linelen, ended = 0, failed = 0;

    E.dirty = 0;
    free(E.filename);
    fnlen = strlen(filename)+1;
    E.filename = malloc(fnlen);
    if (E.filename == NULL) return -1;
    memcpy(E.filename,filename,fnlen);
    E.saved.size = -1;
    E.saved.crc = ~0UL;
    fp = fopen(filename,"r");
    if (!fp) return errno == ENOENT ? 0 : -1;

    E.saved.size = 0;
    while ((linelen = editorReadLine(&line,&linecap,fp,&ended)) >= 0) {
        if (linelen && line[linelen-1] == '\n') line[--linelen] = '\0';
        if (linelen && line[linelen-1] == '\r') line[--linelen] = '\0';
        if (!editorInsertRow(E.numrows,line,linelen)) {
            failed = 1;
            break;
        }
    }
    if (linelen == -2) failed = 1;
    free(line);
    if (fclose(fp) != 0) failed = 1;
    E.dirty = 0;
    return failed ? -1 : 0;
}

/* Stream to a same-drive temporary, then commit only after successful close.
 * Saving requires no second in-memory copy of the document. */
int editorSave(void) {
    char temporary[FS_NAME];
    FILE *fp;
    int j, failed = 0;
    file_stamp written;
    int status;

    if (!E.dirty && E.saved.size >= 0) {
        editorSetStatusMessage("No changes");
        return 0;
    }
    fp = fs_create(temporary,sizeof(temporary),E.filename);
    if (fp == NULL) goto writeerr;
    for (j = 0; j < E.numrows; j++) {
        if (fwrite(E.row[j].chars,1,E.row[j].size,fp) != E.row[j].size ||
            fwrite("\r\n",1,2,fp) != 2) {
            failed = 1;
            break;
        }
    }
    if (putc(CPM_EOF,fp) == EOF || ferror(fp)) failed = 1;
    if (fclose(fp) != 0) failed = 1;
    if (failed) {
        unlink(temporary);
        goto writeerr;
    }
    /* Read the finished temporary so the next save compares the exact
     * CP/M records, including runtime-supplied padding after Ctrl-Z. */
    status = fs_stamp(temporary,&written)
             ? fs_commit(temporary,E.filename,NULL,&E.saved) : 0;
    if (status == FS_CHANGED) {
        editorSetStatusMessage("Disk file changed; edited copy in %s",temporary);
        return 1;
    }
    if (!status) {
        editorSetStatusMessage("Save failed; copy in %s",temporary);
        return 1;
    }
    E.dirty = 0;
    E.saved = written;
    editorSetStatusMessage("Saved");
    return 0;
writeerr:
    editorSetStatusMessage("Can't save! I/O error");
    return 1;
}

/* ============================= Terminal update ============================ */

/* A small fixed size output buffer: escape sequences and text are collected
 * here and written to the console in as few calls as possible. It is flushed
 * when full, so it never touches the (small) heap. */
#define ABUF_SIZE 1024

struct abuf {
    char b[ABUF_SIZE];
    int len;
};

void abFlush(struct abuf *ab) {
    if (ab->len) write(STDOUT_FILENO,ab->b,ab->len);
    ab->len = 0;
}

void abAppend(struct abuf *ab, const char *s, int len) {
    if (ab->len+len > ABUF_SIZE) abFlush(ab);
    memcpy(ab->b+ab->len,s,len);
    ab->len += len;
}

/* VT52 direct cursor addressing: ESC Y <row+32> <col+32>, zero based. */
void abGoto(struct abuf *ab, int row, int col) {
    char seq[4];

    seq[0] = ESC;
    seq[1] = 'Y';
    seq[2] = 32+row;
    seq[3] = 32+col;
    abAppend(ab,seq,4);
}

static int selectedBreak(int row) {
    return marking && ((anchor.y <= row && row < E.cy) ||
                       (E.cy <= row && row < anchor.y));
}

/* A cursor at the end of an exactly full line occupies the next cell. */
static int lastPart(int row) {
    int cols;
    if (row >= E.numrows) return 0;
    cols = E.row[row].rsize;
    if (cols && !(row == E.cy && E.cx == E.row[row].size) && !selectedBreak(row)) cols--;
    return cols / E.screencols;
}

static void stepView(int *row, int *part, int direction) {
    if (direction < 0) {
        if (*part) --*part;
        else if (*row) *part = lastPart(--*row);
    } else if (*part < lastPart(*row)) ++*part;
    else if (*row < E.numrows) {
        ++*row;
        *part = 0;
    }
}

static void moveVertical(int distance) {
    int col, part, row = E.cy, byte = 0, x = 0, next;
    long target;
    col = row < E.numrows ? displayColumn(&E.row[row],E.cx) : 0;
    part = col / E.screencols;
    while (distance) {
        int dir = distance < 0 ? -1 : 1;
        stepView(&row,&part,dir);
        distance -= dir;
    }
    target = (long)part * E.screencols + col % E.screencols;
    if (row < E.numrows) {
        while (byte < E.row[row].size) {
            next = x + charWidth(x,E.row[row].chars[byte]);
            if (next > target && x / E.screencols == part) break;
            x = next;
            ++byte;
        }
    }
    E.cy = row;
    E.cx = byte;
}

/* This function writes the whole screen using VT52 escape sequences
 * starting from the logical state of the editor in the global state 'E'.
 * VT52 has no colors: syntax highlight is not shown, only non printable
 * characters and search matches are drawn in reverse video. Every row is
 * positioned explicitly so nothing depends on newlines or auto wrap. */
void editorRefreshScreen(void) {
    selection sel;
    int selstart, selend;
    int part, cursorpart, cursorrow = 0, start, earliest, firstpart;
    int y, len, rlen, msglen, j, cx, filerow, rev;
    erow *r;
    char status[80], rstatus[80];
    char *c;
    static struct abuf ab; /* static: keep the 1K buffer off the stack */

    sel = selected();
    cx = E.cy < E.numrows ? displayColumn(&E.row[E.cy],E.cx) : 0;
    cursorpart = cx / E.screencols;
    earliest = E.cy;
    firstpart = cursorpart;
    for (y = 1; y < E.screenrows; ++y) stepView(&earliest,&firstpart,-1);
    if (E.rowoff > E.cy || (E.rowoff == E.cy && E.toppart > cursorpart)) {
        E.rowoff = E.cy;
        E.toppart = cursorpart;
    } else if (E.rowoff < earliest || (E.rowoff == earliest && E.toppart < firstpart)) {
        E.rowoff = earliest;
        E.toppart = firstpart;
    }
    filerow = E.rowoff;
    part = E.toppart;
    if (part > lastPart(filerow)) part = E.toppart = lastPart(filerow);
    ab.len = 0;

    abAppend(&ab,"\033n",2); /* ESC n: disable cursor while drawing. */
    for (y = 0; y < E.screenrows; y++) {
        if (filerow == E.cy && part == cursorpart) cursorrow = y;
        abGoto(&ab,y,0);

        if (filerow >= E.numrows) {
            if (E.numrows == 0 && y == E.screenrows/3) {
                char welcome[80];
                int welcomelen = snprintf(welcome,sizeof(welcome),
                    "Kilo editor -- version %s", KILO_VERSION);
                int padding = (E.screencols-welcomelen)/2;
                if (padding) {
                    abAppend(&ab,"~",1);
                    padding--;
                }
                while(padding-- > 0) abAppend(&ab," ",1);
                abAppend(&ab,welcome,welcomelen);
            } else {
                abAppend(&ab,"~",1);
            }
            abAppend(&ab,"\x1bK",2);
            ++filerow;
            continue;
        }

        r = &E.row[filerow];

        selstart = selend = 0;
        if (marking && filerow >= sel.first.y && filerow <= sel.last.y) {
            selstart = filerow == sel.first.y ? displayColumn(r,sel.first.x) : 0;
            selend = filerow == sel.last.y ? displayColumn(r,sel.last.x) : r->rsize;
        }
        start = part * E.screencols;
        len = r->rsize - start;
        rev = 0;
        if (len > 0) {
            if (len > E.screencols) len = E.screencols;
            c = r->render+start;
            for (j = 0; j < len; j++) {
                /* Never send control or 8-bit bytes to the console: show
                 * them as ^A..^Z or '?' in reverse video. */
                int np = ((unsigned char)c[j] < 32 || (unsigned char)c[j] >= 127);
                int col = start+j;
                int want = np || (col >= selstart && col < selend) || (filerow == E.matchrow &&
                                  col >= E.matchstart && col < E.matchend);
                if (want != rev) {
                    abAppend(&ab,want ? "\x1bp" : "\x1bq",2);
                    rev = want;
                }
                if (np) {
                    char sym = (c[j] > 0 && c[j] <= 26) ? '@'+c[j] : '?';
                    abAppend(&ab,&sym,1);
                } else {
                    abAppend(&ab,c+j,1);
                }
            }
            if (rev) abAppend(&ab,"\x1bq",2);
        }
        if (len < E.screencols && selectedBreak(filerow)) {
            abAppend(&ab,"\x1bp \x1bq",5);
            ++len;
        }
        if (len < E.screencols) abAppend(&ab,"\x1bK",2);
        stepView(&filerow,&part,1);
    }

    /* Create a two rows status. First row: */
    abGoto(&ab,E.screenrows,0);
    abAppend(&ab,"\x1bp",2); /* Reverse video on. */
    len = snprintf(status, sizeof(status), "%.20s - %d lines %s",
        E.filename, E.numrows, E.dirty ? "(modified)" : "");
    rlen = snprintf(rstatus, sizeof(rstatus),
        "%d/%d",E.cy+1,E.numrows);
    if (len > E.screencols) len = E.screencols;
    abAppend(&ab,status,len);
    while(len < E.screencols) {
        if (E.screencols - len == rlen) {
            abAppend(&ab,rstatus,rlen);
            break;
        } else {
            abAppend(&ab," ",1);
            len++;
        }
    }
    abAppend(&ab,"\x1bq",2); /* Reverse video off. */

    /* Second row shows E.statusmsg until it is replaced. It is kept one
     * column short of the screen width to avoid scrolling the last line. */
    abGoto(&ab,E.screenrows+1,0);
    msglen = strlen(E.statusmsg);
    if (msglen > E.screencols-1) msglen = E.screencols-1;
    if (msglen > 0) abAppend(&ab,E.statusmsg,msglen);
    abAppend(&ab,"\x1bK",2);

    abGoto(&ab,cursorrow,cx % E.screencols);
    abAppend(&ab,"\033m",2); /* ESC m: enable cursor at its final position. */
    abFlush(&ab);
}

/* Set an editor status message for the second line of the status, at the
 * end of the screen. */
void editorSetStatusMessage(const char *fmt, ...) {
    va_list ap;
    va_start(ap,fmt);
    vsnprintf(E.statusmsg,sizeof(E.statusmsg),fmt,ap);
    va_end(ap);
}

/* =============================== Find mode ================================ */

#define KILO_QUERY_LEN 256

void editorFind(int fd) {
    char query[KILO_QUERY_LEN+1];
    int qlen = 0;
    int last_match = -1; /* Last line where a match was found. -1 for none. */
    int find_next = 0; /* if 1 search next, if -1 search prev. */
    int saved_cx, saved_cy, saved_toppart, saved_rowoff;
    int c;

    query[0] = '\0';

    /* Save the cursor position in order to restore it later. */
    saved_cx = E.cx; saved_cy = E.cy;
    saved_toppart = E.toppart; saved_rowoff = E.rowoff;

    while(1) {
        editorSetStatusMessage(
            "Search: %s (Use ESC/Arrows/Enter)", query);
        editorRefreshScreen();

        c = editorReadKey(fd);
        if (c == DEL_KEY || c == CTRL_H || c == BACKSPACE) {
            if (qlen != 0) query[--qlen] = '\0';
            last_match = -1;
        } else if (c == ESC || c == ENTER) {
            if (c == ESC) {
                E.cx = saved_cx; E.cy = saved_cy;
                E.toppart = saved_toppart; E.rowoff = saved_rowoff;
            }
            E.matchrow = -1;
            editorSetStatusMessage("");
            return;
        } else if (c == ARROW_RIGHT || c == ARROW_DOWN) {
            find_next = 1;
        } else if (c == ARROW_LEFT || c == ARROW_UP) {
            find_next = -1;
        } else if (c >= 0 && c <= 255 && isprint(c)) {
            if (qlen < KILO_QUERY_LEN) {
                query[qlen++] = c;
                query[qlen] = '\0';
                last_match = -1;
            }
        }

        /* Search occurrence. */
        if (last_match == -1) find_next = 1;
        if (find_next) {
            char *match = NULL;
            int match_offset = 0;
            int i, current = last_match;

            for (i = 0; qlen && i < E.numrows; i++) {
                current += find_next;
                if (current == -1) current = E.numrows-1;
                else if (current == E.numrows) current = 0;
                match = strstr(E.row[current].chars,query);
                if (match) {
                    match_offset = match-E.row[current].chars;
                    break;
                }
            }
            find_next = 0;

            /* Highlight */
            E.matchrow = -1;

            if (match) {
                erow *row = &E.row[current];
                last_match = current;
                E.matchrow = current;
                E.matchstart = displayColumn(row,match_offset);
                E.matchend = displayColumn(row,match_offset+qlen);
                E.cy = E.rowoff = current;
                E.cx = match_offset;
                E.toppart = 0;
            }
        }
    }
}

/* ========================= Editor events handling  ======================== */

/* Handle cursor position change because arrow keys were pressed. */
void editorMoveCursor(int key) {
    int rowlen = E.cy < E.numrows ? E.row[E.cy].size : 0;
    switch(key) {
    case ARROW_LEFT:
        if (E.cx) E.cx--;
        else if (E.cy) E.cx = E.row[--E.cy].size;
        break;
    case ARROW_RIGHT:
        if (E.cx < rowlen) E.cx++;
        else if (E.cy < E.numrows) {
            E.cx = 0;
            E.cy++;
        }
        break;
    case ARROW_UP:
        moveVertical(-1);
        break;
    case ARROW_DOWN:
        moveVertical(1);
        break;
    }
    rowlen = E.cy < E.numrows ? E.row[E.cy].size : 0;
    if (E.cx > rowlen) E.cx = rowlen;
}

/* Process events arriving from the standard input, which is, the user
 * is typing stuff on the terminal. */
#define KILO_QUIT_TIMES 3
void editorProcessKeypress(int fd) {
    /* When the file is modified, requires Ctrl-q to be pressed N times
     * before actually quitting. */
    static int quit_times = KILO_QUIT_TIMES;

    int c = editorReadKey(fd);
    selection sel;
    char typed[2];
    sel = selected();
    if (marking && (c==ENTER || c==CTRL_H || c==BACKSPACE || c==DEL_KEY ||
                    c==TAB || (c>=32 && c<256))) {
        if (nonempty(&sel)) {
            typed[0] = c==ENTER ? '\n' : c==CTRL_H || c==BACKSPACE || c==DEL_KEY ? 0 : c;
            typed[1] = 0;
            if (!replaceRange(&sel,typed)) editRefused();
            quit_times=KILO_QUIT_TIMES;
            return;
        }
        marking=0;
    }
    switch(c) {
    case ENTER:         /* Enter */
        editorInsertNewline();
        break;
    case 2: /* Ctrl-B marks the start of a selection. */
        marking=!marking;
        anchor.x=E.cx; anchor.y=E.cy;
        editorSetStatusMessage(marking ? "Select with arrows; Ctrl-C copy, Ctrl-X cut" : "Selection cleared");
        break;
    case CTRL_C:
    case 24: /* Ctrl-X */
        copyRange(&sel,c==24);
        break;
    case 22: /* Ctrl-V */
        if (!clipboard) editorSetStatusMessage("Clipboard empty");
        else if (!replaceRange(&sel,clipboard)) editRefused();
        break;
    case CTRL_Q:        /* Ctrl-q */
        /* Quit if the file was already saved. */
        if (E.dirty && quit_times) {
            editorSetStatusMessage("WARNING!!! File has unsaved changes. "
                "Press Ctrl-Q %d more times to quit.", quit_times);
            quit_times--;
            return;
        }
        editorAtExit();
        exit(0);
        break;
    case CTRL_S:        /* Ctrl-s */
        editorSave();
        break;
    case CTRL_F:
        marking=0;
        editorFind(fd);
        break;
    case BACKSPACE:     /* Backspace */
    case CTRL_H:        /* Ctrl-h */
    case DEL_KEY:
        editorDelChar();
        break;
    case HOME_KEY:
        E.cx = 0;
        E.toppart = 0;
        break;
    case END_KEY:
        E.cx = E.cy < E.numrows ? E.row[E.cy].size : 0;
        break;
    case PAGE_UP:
    case PAGE_DOWN:
        moveVertical(c == PAGE_UP ? -E.screenrows : E.screenrows);
        break;

    case ARROW_UP:
    case ARROW_DOWN:
    case ARROW_LEFT:
    case ARROW_RIGHT:
        editorMoveCursor(c);
        break;
    case CTRL_L: /* ctrl+l, clear screen */
        /* Just refresht the line as side effect. */
        break;
    case ESC:
        marking=0;
        break;
    default:
        editorInsertChar(c);
        break;
    }

    quit_times = KILO_QUIT_TIMES; /* Reset it to the original value. */
}

int editorFileWasModified(void) {
    return E.dirty;
}

void updateWindowSize(void) {
    if (getWindowSize(STDIN_FILENO,STDOUT_FILENO,
                      &E.screenrows,&E.screencols) == -1) {
        fprintf(stderr,"Unable to query the screen for size (columns / rows)\n");
        exit(1);
    }
    E.screenrows -= 2; /* Get room for status bar. */
}

void initEditor(void) {
    E.cx = 0;
    E.cy = 0;
    E.rowoff = 0;
    E.toppart = 0;
    E.numrows = 0;
    E.row = NULL;
    E.rowcap = 0;
    E.dirty = 0;
    E.filename = NULL;
    E.matchrow = -1;
    updateWindowSize();
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr,"Usage: kilo <filename>\n");
        exit(1);
    }

    initEditor();
    if (editorOpen(argv[1]) != 0) {
        fprintf(stderr,"Cannot load complete file (invalid text, line limit, I/O error or insufficient memory)\n");
        return 1;
    }
    enableRawMode(STDIN_FILENO);
    editorSetStatusMessage(
        "HELP: Ctrl-S = save | Ctrl-Q = quit | Ctrl-F = find | Ctrl-B = select");
    while(1) {
        editorRefreshScreen();
        editorProcessKeypress(STDIN_FILENO);
    }
    return 0;
}
