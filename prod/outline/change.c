/* Branch operations use physical intervals. Validate every destination
 * before taking the snapshot so even a rejected edit preserves undo. */
#include <string.h>
#include "change.h"

static void checkpoint(Tree *tree, Undo *undo)
{
    Tree *old = &undo->before;
    old->current = tree->current;
    old->count = tree->count;
    old->dirty = tree->dirty;
    memcpy(old->items, tree->items, tree->count * sizeof(Item));
    undo->valid = 1;
    tree->dirty = 1;
}

void mark_saved(Tree *tree, Undo *undo)
{
    tree->dirty = 0;
    if (undo->valid)
        undo->before.dirty = 1;
}

static const char *restore(Tree *tree, Undo *undo)
{
    Tree *old = &undo->before;
    if (!undo->valid)
        return "Nothing to undo";
    tree->current = old->current;
    tree->count = old->count;
    tree->dirty = old->dirty;
    memcpy(tree->items, old->items, old->count * sizeof(Item));
    undo->valid = 0;
    return NULL;
}

/* Create a gap without copying past the last slot. The caller has
 * checked the complete insertion size, including hidden descendants. */
static void make_room(Tree *tree, int at, int count)
{
    if (at < tree->count)
        memmove(tree->items + at + count, tree->items + at,
                (tree->count - at) * sizeof(Item));
    tree->count += count;
}

static const char *add(Tree *tree, Undo *undo, int action, const char *text)
{
    int at = 0, depth = 0;
    Item *item;
    if (tree->count == MAX_ITEMS)
        return "Outline full";
    if (!tree->count && action != ADD_PEER)
        return "Start with H for a heading";
    if (tree->count) {
        item = &tree->items[tree->current];
        at = branch_end(tree, tree->current);
        depth = item->depth;
        if (action == ADD_CHILD && item->kind == NOTE)
            return "A note cannot have children";
        /* Consecutive notes are peers. On a heading, append at the end
         * of its children so earlier notes stay in reading order. */
        if (action != ADD_PEER && item->kind != NOTE)
            ++depth;
        if (depth > MAX_DEPTH)
            return "Maximum depth reached";
    }
    checkpoint(tree, undo);
    make_room(tree, at, 1);
    item = &tree->items[at];
    item->depth = depth;
    item->kind = action == ADD_NOTE ? NOTE : HEADING;
    strcpy(item->text, text);
    select_item(tree, at);
    return NULL;
}

static void erase_branch(Tree *tree, Undo *undo, int end)
{
    int at = tree->current;
    int previous = visible_step(tree, at, -1);
    checkpoint(tree, undo);
    if (end < tree->count)
        memmove(tree->items + at, tree->items + end, (tree->count - end) * sizeof(Item));
    tree->count -= end - at;
    if (at == tree->count)
        tree->current = previous < 0 ? 0 : previous;
}

static const char *duplicate(Tree *tree, Undo *undo, int end)
{
    int count = end - tree->current;
    if (tree->count + count > MAX_ITEMS)
        return "No room for the entire branch";
    checkpoint(tree, undo);
    make_room(tree, end, count);
    memcpy(tree->items + end, tree->items + tree->current, count * sizeof(Item));
    tree->current = end;
    return NULL;
}

/* Destination is the new first index AFTER removing [at, end).
 * The snapshot supplies the original branch, so only the intervening
 * siblings need to shift. No second temporary branch buffer is needed. */
static void relocate(Tree *tree, Undo *undo, int end, int destination, int delta)
{
    int at = tree->current, length = end - at, i;
    Item *items = tree->items;
    checkpoint(tree, undo);
    if (destination < at)
        memmove(items + destination + length, items + destination,
                (at - destination) * sizeof(Item));
    else if (destination > at)
        memmove(items + at, items + end, (destination - at) * sizeof(Item));
    memcpy(items + destination, undo->before.items + at, length * sizeof(Item));
    for (i = destination; i < destination + length; ++i)
        items[i].depth += delta;
    select_item(tree, destination);
}

static const char *move_branch(Tree *tree, Undo *undo, int action, int end)
{
    int at = tree->current, other, i;
    if (action == PROMOTE) {
        other = parent_of(tree, at);
        if (other < 0)
            return "Already at top level";
        if (tree->items[at].kind == NOTE && !tree->items[other].depth)
            return "A note needs a parent heading";
        /* Preserve the parent's later children. Simply reducing the depth
         * in place would accidentally adopt them into the promoted branch. */
        relocate(tree, undo, end, branch_end(tree, other) - (end - at), -1);
        return NULL;
    }
    other = sibling(tree, at, action == MOVE_DOWN ? 1 : -1);
    if (other < 0)
        return "No sibling in that direction";
    if (action == DEMOTE) {
        if (tree->items[other].kind == NOTE)
            return "Cannot indent under a note";
        for (i = at; i < end; ++i)
            if (tree->items[i].depth == MAX_DEPTH)
                return "Branch would exceed maximum depth";
        relocate(tree, undo, end, at, 1);
    } else if (action == MOVE_UP)
        relocate(tree, undo, end, other, 0);
    else
        relocate(tree, undo, end, branch_end(tree, other) - (end - at), 0);
    return NULL;
}

const char *change(Tree *tree, Undo *undo, int action, const char *text)
{
    int end;
    if (action == REVERT)
        return restore(tree, undo);
    if (action == ADD_PEER || action == ADD_CHILD || action == ADD_NOTE || action == RENAME) {
        if (!text || !valid_text(text))
            return "Enter 1 to 70 printable characters";
        if (action != RENAME)
            return add(tree, undo, action, text);
    }
    if (!tree->count)
        return "No item selected";
    if (action == RENAME) {
        if (strcmp(tree->items[tree->current].text, text)) {
            checkpoint(tree, undo);
            strcpy(tree->items[tree->current].text, text);
        }
        return NULL;
    }
    end = branch_end(tree, tree->current);
    switch (action) {
    case REMOVE:
        erase_branch(tree, undo, end);
        return NULL;
    case DUPLICATE:
        return duplicate(tree, undo, end);
    case PROMOTE:
    case DEMOTE:
    case MOVE_UP:
    case MOVE_DOWN:
        return move_branch(tree, undo, action, end);
    default:
        return "Unknown edit";
    }
}
