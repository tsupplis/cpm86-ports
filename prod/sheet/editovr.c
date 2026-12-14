#include "overlay.h"

/* Worksheet mutations share the reference mapper. The resident caller
 * recalculates only after the complete edit has succeeded. */
const char *ovmain(int op, void *request)
{
    EditRequest *r = request;
    switch (op) {
    case PASTE_RANGE:
        return apply_paste(request);
    case INSERT_AXIS:
        return apply_insert(r->top, r->direction);
    case EDIT_RANGE:
        return apply_edit(r->edit, r->formats);
    default:
        return apply_fill(r->top, r->left, r->bottom, r->right, r->direction);
    }
}
