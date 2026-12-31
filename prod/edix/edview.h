/* Wrapped layout and painting of the active document. */
#ifndef EDVIEW_H
#define EDVIEW_H

/* The command loop owns the view. Zero-initialize it, then set the screen
 * dimensions in cells. Each screen row is a file line and a wrap index. */
typedef struct {
    int line, part;
} screen_row;

typedef struct {
    int height, width; /* editable rows and display columns */
    screen_row top;
    /* Nonzero if, since the last frame, only the caret has moved and at most
     * one line has changed, without adding or removing lines. changed is that
     * line or -1. */
    int moved, changed;
    /* The rest describes the last frame: file lines, caret and its screen
     * row and column, the last wrap index of its line, and whether the caret
     * stood just past a full row. */
    int rows, caret, col, parts, edge;
    screen_row at;
    int goal;          /* one-based preferred column during vertical movement */
    int matchlen;      /* bytes highlighted at the caret during Find */
} editor_view;

void editorMoveCursor(editor_view *view, int key);
void editorRefreshScreen(editor_view *view);
#endif
