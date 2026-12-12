#ifndef EDITOR_H
#define EDITOR_H
#include "fsave.h"

#define MAX_LINE 32766

/* chars owns size bytes plus a NUL. A trailing newline leaves an empty final row. */
typedef struct {
    char *chars;
    int size;
    unsigned char eol; /* 0 at EOF, 1 for LF, 2 for CRLF */
} erow;

/* Zero-based file line and wrapped display row within it. */
typedef struct {
    int line, part;
} screen_row;

typedef struct {
    erow *row; /* numrows owned entries in cap allocated slots */
    int numrows, cap;
    int cx, cy;        /* insertion byte offset and logical row */
    int height, width; /* editable rows and display columns */
    int dirty, eofmark; /* unsaved edits and an input Ctrl-Z terminator */
    int matchlen;      /* bytes highlighted at the caret during Find */
    int marked, ax, ay; /* selection active and its fixed anchor */
    screen_row top;
    int goal; /* one-based preferred screen column for vertical movement */
    file_stamp saved, observed; /* last loaded/saved version and latest conflict */
    int confirm_save, needs_crlf; /* LF conversion can require a save without edits */
    char filename[FS_NAME];
    char message[160];
} editor_state;

/* File-byte range [start, end). Crossing a row boundary includes its newline. */
typedef struct {
    int y, x, endy, endx;
} selection;

extern editor_state E;

/* Copy up to MAX_LINE bytes before row at. Growth may relocate the table. */
int editorInsertRow(int at, const char *s, int len, int eol);
/* Release the row table and its text. Discard or reinitialize doc afterwards. */
void freeRows(editor_state *doc);
/* Invalidate layout from the first changed byte. Use (0, 0) for a new document. */
void changedFrom(int line, int byte);
void editorMoveCursor(int key);

/* Order the anchor and caret. An unmarked range is empty at the caret. */
selection selected(void);
/* Return zero on failure. Only completed edits enter the undo history. */
int applyEdit(int key, selection range);
int copySelection(selection range);
/* If restoration needs memory and fails, the undo record survives for retry. */
int undoEdit(void);
void forgetHistory(void);
void markHistoryDirty(void);

/* Both searches stay within lines. fold is NULL or a 256-byte translation table. */
int replaceAll(char *from, char *to, unsigned char *fold);
/* Scan in direction +1 or -1. A hit moves the caret to the first matched byte. */
int findOccurrence(const char *query, const unsigned char *fold,
                   int row, int column, int direction);
void editorRefreshScreen(void);
void editorLoop(void);
int validName(const char *name);

#define SAVE_OTHER_NAME (-1)
/* Load into empty E. The caller owns any partial rows after failure.
 * allow_new accepts a missing named file as an empty document. */
int editorOpen(char *name, int allow_new);
/* Return 1 on success, 0 on failure, or SAVE_OTHER_NAME to reprompt.
 * A conflict sets confirm_save and leaves the adapter's notice in E.message. */
int editorSave(void);
void editorHelp(void);
#endif
