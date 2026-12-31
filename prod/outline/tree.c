/* The document order is independent of the visible outline. Structural
 * operations and export must see the same intervals even when folded. */
#include <ctype.h>
#include <string.h>
#include "tree.h"

int valid_text(const char *text)
{
    int length = 0;
    while (*text) {
        if ((unsigned char)*text < 32 || (unsigned char)*text > 126)
            return 0;
        ++text;
        if (++length > TEXT_LEN)
            return 0;
    }
    return length != 0;
}

int append_item(Tree *tree, int depth, int kind, const char *text)
{
    Item *item;
    if (tree->count == MAX_ITEMS || depth < 0 || depth > MAX_DEPTH)
        return 0;
    if (kind != HEADING && kind != FOLDED && kind != NOTE)
        return 0;
    if ((!depth && kind == NOTE) || !valid_text(text))
        return 0;
    if (depth) {
        if (!tree->count)
            return 0;
        item = &tree->items[tree->count - 1];
        if (depth > item->depth && (depth != item->depth + 1 || item->kind == NOTE))
            return 0;
    }
    item = &tree->items[tree->count++];
    item->depth = depth;
    item->kind = kind;
    strcpy(item->text, text);
    return 1;
}

int branch_end(const Tree *tree, int index)
{
    int depth = tree->items[index].depth;
    ++index;
    while (index < tree->count && tree->items[index].depth > depth)
        ++index;
    return index;
}

int parent_of(const Tree *tree, int index)
{
    int depth = tree->items[index].depth;
    while (--index >= 0)
        if (tree->items[index].depth < depth)
            return index;
    return -1;
}

int sibling(const Tree *tree, int index, int direction)
{
    int depth = tree->items[index].depth;
    if (direction > 0)
        index = branch_end(tree, index);
    else {
        --index;
        while (index >= 0 && tree->items[index].depth > depth)
            --index;
    }
    if (index < 0 || index == tree->count || tree->items[index].depth != depth)
        return -1;
    return index;
}

/* Reveal only ancestors of the target. Preserve its own fold state and
 * the state of unrelated branches, including those skipped by a search. */
void select_item(Tree *tree, int index)
{
    tree->current = index;
    while ((index = parent_of(tree, index)) >= 0)
        tree->items[index].kind = HEADING;
}

int visible_step(const Tree *tree, int index, int direction)
{
    int previous, ancestor, depth = tree->items[index].depth;
    if (direction > 0) {
        if (tree->items[index].kind == FOLDED)
            index = branch_end(tree, index);
        else
            ++index;
        return index < tree->count ? index : -1;
    }
    if (!index)
        return -1;
    /* The preceding physical record might be the last hidden descendant
     * of a folded sibling. Its outermost closed ancestor is visible.
     * Ancestors above that sibling also contain the visible index, so
     * they are open and need no search. */
    previous = ancestor = index - 1;
    while (tree->items[ancestor].depth > depth) {
        ancestor = parent_of(tree, ancestor);
        if (tree->items[ancestor].kind == FOLDED)
            previous = ancestor;
    }
    return previous;
}

void move_cursor(Tree *tree, int distance)
{
    int next, direction = distance > 0 ? 1 : -1;
    if (!tree->count)
        return;
    while (distance) {
        next = visible_step(tree, tree->current, direction);
        if (next < 0)
            break;
        tree->current = next;
        distance -= direction;
    }
}

/* Folding changes the view only. Save records the view, but navigation
 * and search do not consume the last undo or prompt for a save on exit. */
void toggle_branch(Tree *tree)
{
    Item *item;
    if (!tree->count || branch_end(tree, tree->current) == tree->current + 1)
        return;
    item = &tree->items[tree->current];
    item->kind = item->kind == HEADING ? FOLDED : HEADING;
}

void fold_all(Tree *tree, int fold)
{
    int i;
    if (!tree->count)
        return;
    if (fold)
        while (tree->items[tree->current].depth)
            tree->current = parent_of(tree, tree->current);
    for (i = 0; i + 1 < tree->count; ++i)
        if (tree->items[i + 1].depth > tree->items[i].depth)
            tree->items[i].kind = fold ? FOLDED : HEADING;
}

static int contains(const char *text, const char *query)
{
    int i;
    while (*text) {
        for (i = 0; query[i] && toupper(text[i]) == toupper(query[i]); ++i)
            ;
        if (!query[i])
            return 1;
        ++text;
    }
    return 0;
}

/* Search once around the physical document, starting after the cursor.
 * A miss leaves both the selection and the visible branches unchanged. */
int find_next(Tree *tree, const char *query)
{
    int i = tree->current, remaining = tree->count;
    while (remaining--) {
        if (++i == tree->count)
            i = 0;
        if (contains(tree->items[i].text, query)) {
            select_item(tree, i);
            return 1;
        }
    }
    return 0;
}
