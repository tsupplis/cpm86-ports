#ifndef EDITOR_H
#define EDITOR_H
#include "fsave.h"

#define MAX_LINE 32766
typedef struct {
    char *chars;
    int size;
    unsigned char eol; /* 0 at EOF, 1 for LF, 2 for CRLF */
} erow;

/* One physical screen row within a logical file line. */
typedef struct {
    int line, part;
} screen_row;

typedef struct {
    erow *row;
    int numrows, cap, cx, cy, height, width, dirty, eofmark;
    int matchlen, marked, ax, ay;
    screen_row top;
    int goal; /* one-based preferred screen column for vertical movement */
    file_stamp saved, observed;
    int confirm_save, needs_crlf;
    char filename[FS_NAME];
    char message[160];
} editor_state;
/* Ordered half-open range. Columns index stored bytes, before tab expansion. */
typedef struct {
    int y, x, endy, endx;
} selection;

/* The application owns the active document; a failed Open restores it. */
extern editor_state E;
int editorInsertRow(int at, const char *s, int len, int eol);
void freeRows(editor_state *doc);
void changedFrom(int line, int byte);
void editorMoveCursor(int key);
selection selected(void);
int applyEdit(int key, selection range);
int copySelection(selection range);
int undoEdit(void);
void forgetHistory(void);
void markHistoryDirty(void);
int replaceAll(char *from, char *to, unsigned char *fold);
int findOccurrence(const char *query, const unsigned char *fold,
                   int row, int column, int direction);
void editorRefreshScreen(void);
void editorLoop(void);
int validName(const char *name);

/* On a save conflict the adapter sets confirm_save and leaves a short notice
 * in message, including any retained copy. Commands append the key hint.
 * The local file adapter loads into an empty document. Save returns 1
 * on success, 0 on failure, or SAVE_OTHER_NAME to prompt for another name. */
#define SAVE_OTHER_NAME (-1)
int editorOpen(char *name, int allow_new);
int editorSave(void);
void editorHelp(void);
#endif
