/* Exercise the production editing code without keyboard or display delays.
 * Each process starts with one line of 'a' bytes, without a line ending. */
#include <stdio.h>
#include <string.h>
#include "edcore.h"
#include "docfile.h"

#define TYPED 6000
#define SEARCHES 30

int main(int argc, char **argv)
{
    int i, length;
    const char *name;
    if (argc != 2 || !editorOpen("B:LINE.TXT", 0))
        return 1;
    name = argv[1];
    length = editorLine(0).size;
    if (editorRows() != 1 || length != 1024)
        return 1;
    if (!strcmp(name, "1")) {
        editorPlace(0, length);
        for (i = 0; i < TYPED; ++i)
            if (!editText(EDIT_TYPE, 'b', selected()))
                return 2;
        if (editorLine(0).size != length + TYPED ||
            strspn(editorLine(0).chars, "a") != length ||
            strspn(editorLine(0).chars + length, "b") != TYPED)
            return 3;
    } else if (!strcmp(name, "2")) {
        editorPlace(0, length / 2);
        for (i = 0; i < TYPED; ++i)
            if (!editText(EDIT_TYPE, 'b', selected()) || !undoEdit())
                return 4;
        if (editorState()->dirty || editorState()->cx != length / 2 ||
            editorLine(0).size != length || strspn(editorLine(0).chars, "a") != length)
            return 5;
    } else if (!strcmp(name, "3")) {
        for (i = 0; i < SEARCHES; ++i) {
            if (!findOccurrence("aa", NULL, 0, length - 1, -1) ||
                editorState()->cx != length - 2 ||
                findOccurrence("ab", NULL, 0, length - 1, -1))
                return 6;
        }
    } else
        return 7;
    puts("BENCH PASS");
    return 0;
}
