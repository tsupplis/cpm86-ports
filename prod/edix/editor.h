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

/* Only the loader may build a second table. The active table and all
 * writable row pointers stay in edcore.c. */
typedef struct {
    erow *row;
    int numrows, cap;
} row_table;

typedef struct {
    const char *chars;
    int size, eol;
} line_view;

typedef struct {
    int cx, cy;         /* insertion byte offset and zero-based logical row */
    int marked, ax, ay; /* selection active and its fixed anchor */
    int dirty;          /* edited since the last successful open or save */
    int overwrite;      /* typing mode persists across Open and Undo */
    char filename[FS_NAME];
    char message[160];
} editor_state;

/* File-byte range [start, end). Crossing a row boundary includes its newline. */
typedef struct {
    int y, x, endy, endx;
} selection;

/* Read-only access to the single active document. The state address is
 * stable. A line borrows its text only until the next edit, undo or open. */
const editor_state *editorState(void);
int editorRows(void);
line_view editorLine(int line);
/* Position within an existing row. Moving preserves the anchor. Marking
 * starts a selection at the current insertion point, zero clears it. */
void editorPlace(int line, int byte);
void editorMark(int active);
/* Move one stored byte or line break. Direction is -1 or +1. */
void editorStepByte(int direction);
/* Copy at most 159 message bytes. The buffer remains owned by the core. */
void editorMessage(const char *text);

/* Copy len bytes (0..MAX_LINE) before row at. Growth may relocate doc->row.
 * On failure the original table and its contents remain valid. */
int editorInsertRow(row_table *doc, int at, const char *s, int len, int eol);
/* Finish a staged load exactly once. Discard doc after either operation.
 * freeRows releases partial input. installDocument takes ownership of all
 * rows, resets history and retains the clipboard. */
void freeRows(row_table *doc);
void installDocument(row_table *doc, const char *name);
/* Publish the name and clean undo position only after a successful commit. */
void markSaved(const char *name);

/* Order the anchor and caret. An unmarked range is empty at the caret. */
selection selected(void);
/* INSERT_KEY toggles typing mode without editing the document. At end of
 * line overwrite inserts normally. An active selection always takes priority.
 * Return zero on failure. Only completed edits enter the undo history. */
int applyEdit(int key, selection range);
int copySelection(selection range);
/* Restore text, caret, selection and dirty state relative to the last save.
 * Undo of a typed byte needs no allocation. A selection replacement
 * can require memory. Failed restoration leaves the entry available for retry. */
int undoEdit(void);

/* Both searches stay within lines. fold is NULL or a 256-byte translation table. */
int replaceAll(char *from, char *to, unsigned char *fold);
/* Review non-overlapping changes from the start of the original document.
 * The caret temporarily points at the match. The callback may display and
 * prompt, but must not edit or move. REST accepts this and all later changes.
 * CANCEL or allocation failure discards every decision. The completed set
 * is one undo entry. Return zero only on failure. */
enum match_action { MATCH_SKIP, MATCH_YES, MATCH_REST, MATCH_CANCEL };
typedef int (*match_prompt)(int length);
int replaceMatches(char *from, char *to, unsigned char *fold, match_prompt review);
/* Scan in direction +1 or -1 from an inclusive byte offset, wrapping once.
 * Overlapping matches count. A miss leaves the caret unchanged. */
int findOccurrence(const char *query, const unsigned char *fold,
                   int row, int column, int direction);

/* The command loop owns the view. Zero-initialize it, then set the screen
 * dimensions in cells. Each screen row is a file line and a wrap index. */
typedef struct {
    int line, part;
} screen_row;

typedef struct {
    int height, width; /* editable rows and display columns */
    screen_row top;
    int goal;          /* one-based preferred column during vertical movement */
    int matchlen;      /* bytes highlighted at the caret during Find */
} editor_view;

/* The single view consumes the earliest changed byte since its last read.
 * A zero return means the existing column checkpoints are still valid. */
int editorTakeChange(int *line, int *byte);
void editorMoveCursor(editor_view *view, int key);
void editorRefreshScreen(editor_view *view);
/* Startup supplies the modal F1 page for both editing and prompts. */
typedef void (*help_page)(int height);
void editorLoop(help_page help, int height, int width);
int validName(const char *name);

#define SAVE_OTHER_NAME (-1)
/* Replace the document only after a complete load. An empty name opens an
 * untitled buffer. allow_new also accepts a missing file. Failure returns
 * zero and leaves the current document and undo history intact. Opening
 * always cancels a pending overwrite, including on failure. */
int editorOpen(const char *name, int allow_new);
/* Save As always writes, even for an unchanged buffer. Both saves return
 * 1 on success, 0 on failure or SAVE_OTHER_NAME to request another path.
 * Only success updates the name, disk stamp and undo baseline. */
int editorSave(void);
int editorSaveAs(char *name);
/* On conflict, repeat the save for the same name to confirm the observed
 * version. The command loop cancels this permission on any other key. */
int overwritePending(void);
void cancelOverwrite(void);
#endif
