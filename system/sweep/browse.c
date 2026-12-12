#include <stdlib.h>
#include <string.h>
#include "sweep.h"

static int visible(const Browser *b, int i)
{
    return b->all || !(b->entries[i].hidden || b->entries[i].system);
}

static void first_visible(Browser *b)
{
    int i;
    b->current = -1;
    for (i = 0; i < b->count; ++i)
        if (visible(b, i)) {
            b->current = i;
            break;
        }
}

int browse_open(Browser *b, Area area, const char *pattern)
{
    Entry *entries;
    int count;
    if (!disk_scan(area, pattern, &entries, &count))
        return 0;
    free(b->entries);
    b->entries = entries;
    b->count = count;
    b->area = area;
    strcpy(b->pattern, pattern);
    first_visible(b);
    return 1;
}

void browse_step(Browser *b, int direction, int steps)
{
    if (b->current < 0)
        return;
    while (steps--) {
        do {
            b->current += direction;
            if (b->current < 0)
                b->current = b->count - 1;
            if (b->current == b->count)
                b->current = 0;
        } while (!visible(b, b->current));
    }
}

int browse_find(Browser *b, const char *pattern)
{
    int i;
    for (i = 0; i < b->count; ++i)
        if (visible(b, i) && name_matches(b->entries[i].name, pattern)) {
            b->current = i;
            return 1;
        }
    return 0;
}

void browse_filter(Browser *b)
{
    b->all = !b->all;
    if (b->current < 0 || !visible(b, b->current))
        first_visible(b);
}

void browse_remove(Browser *b)
{
    int i = b->current;
    --b->count;
    memmove(b->entries + i, b->entries + i + 1, (b->count - i) * sizeof(Entry));
    if (i == b->count || !visible(b, i))
        first_visible(b);
}

/* Preserve tags and selection as the renamed file moves in sort order.
 * A rename outside the active wildcard removes it from this snapshot. */
void browse_renamed(Browser *b, const char *name)
{
    int i = b->current;
    Entry moved;
    moved = b->entries[i];
    if (!name_matches(name, b->pattern)) {
        browse_remove(b);
        return;
    }
    strcpy(moved.name, name);
    while (i && strcmp(b->entries[i - 1].name, name) > 0) {
        b->entries[i] = b->entries[i - 1];
        --i;
    }
    while (i + 1 < b->count && strcmp(b->entries[i + 1].name, name) < 0) {
        b->entries[i] = b->entries[i + 1];
        ++i;
    }
    b->entries[i] = moved;
    b->current = i;
}
