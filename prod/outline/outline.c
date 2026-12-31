/* Application controller. Only the command loop owns the live tree,
 * undo lifetime, last search and the terminal session. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "tree.h"
#include "change.h"
#include "files.h"
#include "keys.h"
#include "editor.h"
#include "screen.h"

static Tree outline;
static Undo undo;
static char query[TEXT_LEN + 1];

static const char *entry(int action)
{
    char text[TEXT_LEN + 1];
    const char *prompt;
    text[0] = 0;
    if (action == RENAME) {
        if (!outline.count)
            return "Start with H for a heading";
        strcpy(text, outline.items[outline.current].text);
        prompt = "Edit: ";
    } else if (action == ADD_NOTE)
        prompt = "Note: ";
    else if (action == ADD_CHILD)
        prompt = "Child: ";
    else
        prompt = "Heading: ";
    if (!edit_line(prompt, text, TEXT_LEN) || !*text)
        return NULL;
    return change(&outline, &undo, action, text);
}

static const char *search(int repeat)
{
    char text[TEXT_LEN + 1];
    if (!repeat || !*query) {
        text[0] = 0;
        if (!edit_line("Find: ", text, TEXT_LEN) || !*text)
            return NULL;
        strcpy(query, text);
    }
    return find_next(&outline, query) ? "Found - G for next" : "No match";
}

static const char *load(void)
{
    char name[NAME_LEN + 1];
    const char *error;
    if (outline.dirty)
        return "Save changes before opening another outline";
    name[0] = 0;
    if (!edit_line("Open .OTL: ", name, NAME_LEN) || !*name)
        return NULL;
    error = open_outline(&outline, name);
    if (error)
        return error;
    undo.valid = 0;
    query[0] = 0;
    return "Opened";
}

static const char *save(int key)
{
    char name[NAME_LEN + 1];
    int plain = key == 'E';
    const char *error, *warning, *target = NULL;
    if (key != 'S' || !*active_name()) {
        name[0] = 0;
        if (!edit_line(plain ? "Export .TXT: " : "Save .OTL: ", name, NAME_LEN) || !*name)
            return NULL;
        target = name;
    }
    error = write_outline(&outline, target, plain, &warning);
    if (error)
        return error;
    if (plain)
        return "Exported all items";
    mark_saved(&outline, &undo);
    return warning ? warning : "Saved";
}

/* Left closes an open heading before climbing. Right opens a closed
 * heading before descending. Neither action visits an invisible item. */
static void horizontal(int right)
{
    int at = outline.current, parent, children;
    if (!outline.count)
        return;
    children = branch_end(&outline, at) > at + 1;
    if (right) {
        if (children) {
            if (outline.items[at].kind == FOLDED)
                toggle_branch(&outline);
            else
                ++outline.current;
        }
    } else if (children && outline.items[at].kind == HEADING)
        toggle_branch(&outline);
    else {
        parent = parent_of(&outline, at);
        if (parent >= 0)
            outline.current = parent;
    }
}

static const char *command(int key)
{
    switch (key) {
    case 'H':
        return entry(ADD_PEER);
    case 'A':
        return entry(ADD_CHILD);
    case 'N':
        return entry(ADD_NOTE);
    case K_ENTER:
        return entry(RENAME);
    case 'P':
        return change(&outline, &undo, PROMOTE, NULL);
    case 'T':
    case '\t':
        return change(&outline, &undo, DEMOTE, NULL);
    case 'U':
    case 'D':
        return change(&outline, &undo, key == 'U' ? MOVE_UP : MOVE_DOWN, NULL);
    case 'C':
        return change(&outline, &undo, DUPLICATE, NULL);
    case 'X':
        if (outline.count && confirm("Delete item and all descendants?"))
            return change(&outline, &undo, REMOVE, NULL);
        break;
    case 'Z':
        return change(&outline, &undo, REVERT, NULL);
    case 'F':
    case 'G':
        return search(key == 'G');
    case 'O':
        return load();
    case 'S':
    case 'W':
    case 'E':
        return save(key);
    case 'J':
    case K_DOWN:
        move_cursor(&outline, 1);
        break;
    case 'K':
    case K_UP:
        move_cursor(&outline, -1);
        break;
    case K_PGUP:
    case K_PGDN:
        move_cursor(&outline, key == K_PGUP ? -PAGE_ROWS : PAGE_ROWS);
        break;
    case K_HOME:
    case K_END:
        move_cursor(&outline, key == K_HOME ? -MAX_ITEMS : MAX_ITEMS);
        break;
    case K_LEFT:
    case K_RIGHT:
        horizontal(key == K_RIGHT);
        break;
    case ' ':
        toggle_branch(&outline);
        break;
    case '-':
    case '+':
        fold_all(&outline, key == '-');
        break;
    case '?':
        show_help();
        break;
    default:
        return "Press ? for commands";
    }
    return NULL;
}

int main(int argc, char **argv)
{
    const char *message = NULL;
    int key;
    rsvstk(4096);
    if (argc > 2) {
        puts("Use OUTLINE [FILE.OTL]");
        return 1;
    }
    if (argc == 2) {
        message = open_outline(&outline, argv[1]);
        if (message) {
            puts(message);
            return 1;
        }
    }
    screen_open();
    for (;;) {
        screen_draw(&outline, active_name(), message);
        key = read_key();
        if (key >= 'a' && key <= 'z')
            key = toupper(key);
        if (key == 'Q') {
            if (!outline.dirty || confirm("Discard unsaved changes?"))
                break;
            message = NULL;
        } else
            message = command(key);
    }
    screen_close();
    return 0;
}
