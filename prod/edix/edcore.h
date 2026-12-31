/* The single active document: rows, caret, selection, undo and search. */
#ifndef EDCORE_H
#define EDCORE_H

#define DOC_NAME 128 /* bytes in a filename, including its NUL */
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
    int dirty;          /* any edit or undo since the last successful open or save */
    int overwrite;      /* typing mode persists across Open and Undo */
    char filename[DOC_NAME];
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
/* Most rows a document can hold, including the final row at EOF. */
int editorMaxRows(void);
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
/* Adopt the name and clear the dirty flag only after a successful commit. */
void markSaved(const char *name);

/* Order the anchor and caret. An unmarked range is empty at the caret. */
selection selected(void);
/* A byte is used only for EDIT_TYPE. Only completed text changes enter undo
 * history. Consecutive typed bytes share one entry until the caret moves,
 * the selection changes, the document is saved or another operation runs.
 * So do consecutive bytes erased in one direction. A line join is separate. */
enum edit_action {
    EDIT_TYPE, EDIT_SPLIT, EDIT_ERASE_LEFT, EDIT_ERASE_RIGHT,
    EDIT_CUT, EDIT_PASTE, EDIT_MODE
};
int editText(enum edit_action action, int byte, selection range);
int copySelection(selection range);
/* Restore text, caret and selection.
 * Undoing typing or an immediate run of erased bytes needs no allocation,
 * except typing that replaced a selection.
 * Restoring a rebuilt row or a block can need space. Failure leaves
 * the undo entry available for retry. */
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

/* The single view consumes the earliest changed byte since its last read.
 * A zero return means the existing column checkpoints are still valid. */
int editorTakeChange(int *line, int *byte);
#endif
