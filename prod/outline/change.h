#ifndef CHANGE_H
#define CHANGE_H

#include "tree.h"

/* The application owns the snapshot. Only successful mutations replace it.
 * A save keeps undo available but makes the old version an unsaved change. */
typedef struct {
    Tree before;
    int valid;
} Undo;

enum { ADD_PEER, ADD_CHILD, ADD_NOTE, RENAME, MOVE_UP, MOVE_DOWN,
       PROMOTE, DEMOTE, DUPLICATE, REMOVE, REVERT };

/* Text is required only for add and rename. NULL means success. On
 * failure the borrowed diagnostic describes why the tree was untouched. */
const char *change(Tree *tree, Undo *undo, int action, const char *text);
void mark_saved(Tree *tree, Undo *undo);

#endif
