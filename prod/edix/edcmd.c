/* Interactive commands, prompts and document switching.
 * Derived from Kilo. Copyright (c) 2016 Salvatore Sanfilippo.
 * Copyright (c) 2026 tsupplis. See LICENSE.md. */

#include <stdio.h>
#include <string.h>
#include "edcore.h"
#include "edview.h"
#include "docfile.h"
#include "edcmd.h"
#include "screen.h"
#include "profile.h"
#define PROMPT_LIMIT 64

/* One viewport for the lifetime of the command loop, including prompts. */
static editor_view view;
static help_page help; /* supplied by startup, also used during match review */

/* Only a prompt can consume Ctrl-Q as cancel. It must never reach the
 * document's quit command, including after an overlong input. */
static int readSearchKey(void)
{
    int key = editorReadKey();
    return key == CTRL_KEY('Q') ? ESC_KEY : key;
}

/* Consume the rest of an overlong field inside the prompt. A pasted
 * suffix must never be interpreted as editor commands or document text. */
static void rejectLongPrompt(int limit, int search_prompt)
{
    int key;
    char notice[64];
    sprintf(notice, "%d-byte limit. Enter or Esc to cancel.", limit);
    editorMessage(notice);
    editorRefreshScreen(&view);
    do {
        key = search_prompt ? readSearchKey() : editorReadKey();
    } while (key != ENTER_KEY && key != ESC_KEY);
    sprintf(notice, "Input exceeds %d bytes. Cancelled.", limit);
    editorMessage(notice);
}

/* Repeat uses the last accepted query and its case mode. The prompt may
 * already have switched modes for a different search. */
static char last_query[PROMPT_LIMIT + 1];
static int last_folded;

/* A selected match keeps its byte start in the anchor and its end at the
 * insertion cursor. Repeat from the start so overlapping hits stay reachable. */
static void acceptMatch(int length)
{
    if (SEARCH_SELECTS_MATCH) {
        editorMark(1);
        editorPlace(editorState()->cy, editorState()->cx + length);
    }
}

static int search_folded = SEARCH_DEFAULT_FOLDED;

static void repeatFind(int direction)
{
    const editor_state *doc = editorState();
    unsigned char fold[256];
    selection start;
    int row = doc->cy, col = doc->cx;
    start = selected();
    if (!*last_query) {
        editorMessage("Use Ctrl-F to enter search text.");
        return;
    }
    if (SEARCH_SELECTS_MATCH) {
        row = start.y;
        col = start.x;
    }
    if (last_folded)
        caseTable(fold);
    editorMark(0);
    if (!findOccurrence(last_query, last_folded ? fold : NULL, row, col + direction, direction)) {
        editorMessage("Text not found.");
        return;
    }
    editorMessage(last_query);
    acceptMatch(strlen(last_query));
}

/* Keep the most recently typed bytes in view, including on 40-column DOS. */
static void showPrompt(const char *label, const char *text, int length)
{
    char prompt[81];
    int visible = view.width - (int)strlen(label) - 1;
    sprintf(prompt, "%s%s", label, text + (length > visible ? length - visible : 0));
    editorMessage(prompt);
    editorRefreshScreen(&view);
}

/* Preview uses the real caret so the viewport follows each hit. Keep the
 * entry position and viewport for cancellation or a miss. */
typedef struct {
    int x, y, marked;
    int row, col; /* where a new or changed pattern starts searching */
    screen_row top;
} find_origin;

static void leaveOrigin(find_origin *from)
{
    const editor_state *doc = editorState();
    selection s;
    s = selected();
    from->x = doc->cx;
    from->y = doc->cy;
    from->marked = doc->marked;
    from->row = SEARCH_SELECTS_MATCH ? s.y : doc->cy;
    from->col = SEARCH_SELECTS_MATCH ? s.x + doc->marked : doc->cx;
    from->top = view.top;
    editorMark(0);
}

/* The core still holds the old anchor, although it is no longer active. */
static void returnToOrigin(const find_origin *from)
{
    const editor_state *doc = editorState();
    if (from->marked) {
        editorPlace(doc->ay, doc->ax);
        editorMark(1);
    }
    editorPlace(from->y, from->x);
    view.top = from->top;
}

/* Direction of a key that visits another match, or zero for other keys. */
static int matchStep(int key)
{
    switch (key) {
    case ARROW_UP: case ARROW_LEFT: case CTRL_KEY('P'): return -1;
    case ARROW_DOWN: case ARROW_RIGHT: case CTRL_KEY('N'): return 1;
    }
    return 0;
}

static void editorFind(int folded)
{
    const editor_state *doc = editorState();
    char query[PROMPT_LIMIT + 1];
    unsigned char fold[256];
    find_origin from;
    int len = 0, row, col, step, c;
    leaveOrigin(&from);
    if (folded)
        caseTable(fold);
    for (;;) {
        query[len] = 0;
        showPrompt(folded ? "Find (ignore case): " : FIND_EXACT_LABEL, query, len);
        c = readSearchKey();
        if (c == ENTER_KEY || c == ESC_KEY)
            break;
        if (c == HELP_KEY) {
            help(view.height);
            continue;
        }
        row = from.row;
        col = from.col;
        step = matchStep(c);
        if (step) {
            if (view.matchlen) {
                row = doc->cy;
                col = doc->cx + step;
            }
        } else if (c == CTRL_KEY('S')) {
            search_folded = folded = !folded;
            if (folded)
                caseTable(fold);
        } else if (c == BACKSPACE_KEY && len)
            query[--len] = 0;
        else if (c == TAB_KEY || (c >= 32 && c <= 255)) {
            if (len == PROMPT_LIMIT) {
                rejectLongPrompt(PROMPT_LIMIT, 1);
                view.matchlen = 0;
                returnToOrigin(&from);
                return;
            }
            query[len++] = (char)c;
            query[len] = 0;
        } else
            continue;
        view.matchlen = len && findOccurrence(query, folded ? fold : NULL, row, col,
                                              step ? step : 1) ? len : 0;
    }
    /* Enter in an empty field reuses the last search. */
    if (c == ENTER_KEY && !len && SEARCH_SELECTS_MATCH && *last_query) {
        strcpy(query, last_query);
        len = strlen(query);
        if (findOccurrence(query, folded ? fold : NULL, from.row, from.col, 1))
            view.matchlen = len;
    }
    if (c == ENTER_KEY && len) {
        strcpy(last_query, query);
        last_folded = folded;
    }
    editorMessage(c == ENTER_KEY && len && !view.matchlen ? "Text not found." : "");
    if (c == ENTER_KEY && view.matchlen)
        acceptMatch(len);
    else
        returnToOrigin(&from);
    view.matchlen = 0;
}

enum prompt_kind { NAME_FIELD, LINE_FIELD, PATTERN_FIELD, REVIEW_FIELD, REPLACEMENT_FIELD };

/* Ctrl-S changes the search preference only while entering a pattern.
 * Search and replacement text accept literal tabs. */
static int textPrompt(const char *label, char *text, int limit, enum prompt_kind kind,
                      int *folded)
{
    int key, len = 0;
    const char *caption;
    for (;;) {
        text[len] = 0;
        caption = label;
        if (kind == PATTERN_FIELD)
            caption = *folded ? "Replace all (ignore case): " : REPLACE_EXACT_LABEL;
        if (kind == REVIEW_FIELD)
            caption = *folded ? "Review (ignore case): " : "Review (exact case): ";
        showPrompt(caption, text, len);
        key = kind != NAME_FIELD ? readSearchKey() : editorReadKey();
        if (key == CTRL_KEY('S') && (kind == PATTERN_FIELD || kind == REVIEW_FIELD)) {
            search_folded = *folded = !*folded;
            continue;
        }
        if (key == ESC_KEY || key == ENTER_KEY) {
            if (key == ENTER_KEY)
                return 1;
            editorMessage("Cancelled.");
            return 0;
        }
        if (key == HELP_KEY)
            help(view.height);
        else if (key == BACKSPACE_KEY && len)
            --len;
        else if ((kind != NAME_FIELD && key == TAB_KEY) || (key >= 32 && key <= 255)) {
            if (len == limit) {
                rejectLongPrompt(limit, kind != NAME_FIELD);
                return 0;
            }
            text[len++] = (char)key;
        }
    }
}

/* Parse a one-based logical line. Five digits can overflow a 16-bit int,
 * so narrow only after validating the full number against the document. */
static void goToLine(void)
{
    char input[6], message[48];
    int i;
    long number = 0;
    if (!textPrompt("Go to line: ", input, 5, LINE_FIELD, NULL))
        return;
    for (i = 0; input[i] >= '0' && input[i] <= '9'; ++i)
        number = number * 10 + input[i] - '0';
    if (input[i] || number < 1 || number > editorRows()) {
        sprintf(message, "Enter a line from 1 to %d.", editorRows());
        editorMessage(message);
        return;
    }
    editorMark(0);
    editorPlace((int)number - 1, 0);
    editorMessage("");
}

/* The core keeps the original text intact during the entire review. */
static int confirmMatch(int length)
{
    int key;
    for (;;) {
        view.matchlen = length;
        editorMessage("Y replace  N skip  A all  Esc cancel");
        editorRefreshScreen(&view);
        view.matchlen = 0;
        key = readSearchKey();
        switch (key) {
        case 'Y': case 'y': return MATCH_YES;
        case 'N': case 'n': return MATCH_SKIP;
        case 'A': case 'a': return MATCH_REST;
        case ESC_KEY: return MATCH_CANCEL;
        case HELP_KEY: help(view.height); break;
        }
    }
}

static int editorReplace(int folded, int review)
{
    char from[PROMPT_LIMIT + 1], to[PROMPT_LIMIT + 1];
    unsigned char table[256];
    screen_row top;
    int ok;
    if (!textPrompt(NULL, from, PROMPT_LIMIT, review ? REVIEW_FIELD : PATTERN_FIELD, &folded))
        return 1;
    if (!*from) {
        editorMessage("Replace cancelled.");
        return 1;
    }
    if (!textPrompt("With: ", to, PROMPT_LIMIT, REPLACEMENT_FIELD, NULL))
        return 1;
    if (folded)
        caseTable(table);
    if (!review)
        return replaceAll(from, to, folded ? table : NULL);
    top = view.top;
    ok = replaceMatches(from, to, folded ? table : NULL, confirmMatch);
    view.top = top;
    return ok;
}

static int promptName(const char *label, char *name)
{
    if (!textPrompt(label, name, DOC_NAME - 1, NAME_FIELD, NULL))
        return 0;
    if (!validName(name)) {
        editorMessage("Invalid filename.");
        return 0;
    }
    return 1;
}

static void openDocument(void)
{
    char name[DOC_NAME];
    int key;
    if (!promptName("Open: ", name))
        return;
    if (editorState()->dirty) {
        editorMessage("Discard changes and open? Y/N");
        editorRefreshScreen(&view);
        key = editorReadKey();
        if (key != 'Y' && key != 'y') {
            editorMessage("Open cancelled.");
            return;
        }
    }
    if (!editorOpen(name, 0))
        editorMessage(editorOpenError());
}

/* The file adapter may name a recovery copy. Keep that information on
 * screen through a confirmation or a cancellation, including on CP/M. */
static void overwriteNotice(const char *message, const char *suffix)
{
    char notice[160];
    int length = strlen(message), room = sizeof(notice) - 1 - strlen(suffix);
    if (length > room)
        length = room;
    memcpy(notice, message, length);
    strcpy(notice + length, suffix);
    editorMessage(notice);
}

/* Ordinary Save returns to the loop for confirmation. Save As keeps the
 * proposed name local while the user confirms an overwrite or retries. */
static void saveDocument(int choose_name)
{
    const editor_state *doc = editorState();
    char name[DOC_NAME], notice[160];
    const char *prompt = "Save as: ";
    int status;
    if (!choose_name && *doc->filename) {
        status = editorSave();
        if (overwritePending())
            overwriteNotice(doc->message, " Ctrl-S replaces.");
        if (status != SAVE_OTHER_NAME)
            return;
        prompt = RETRY_NAME_LABEL;
    }
    while (promptName(prompt, name)) {
        do {
            status = editorSaveAs(name);
            if (overwritePending()) {
                strcpy(notice, doc->message);
                overwriteNotice(notice, " Ctrl-S replaces.");
                editorRefreshScreen(&view);
                if (editorReadKey() != CTRL_KEY('S')) {
                    cancelOverwrite();
                    overwriteNotice(notice, " Save cancelled.");
                }
            }
        } while (overwritePending());
        if (status != SAVE_OTHER_NAME)
            return;
        prompt = RETRY_NAME_LABEL;
    }
}

/* Only commands interpret key codes. Text and undo operate on bytes
 * and ranges, independent of the keyboard or console. */
int applyEdit(int key, selection range)
{
    enum edit_action action;
    switch (key) {
    case CTRL_KEY('K'):
    case INSERT_KEY:    action = EDIT_MODE; break;
    case BACKSPACE_KEY: action = EDIT_ERASE_LEFT; break;
    case DEL_KEY:       action = EDIT_ERASE_RIGHT; break;
    case ENTER_KEY:     action = EDIT_SPLIT; break;
    case CTRL_KEY('X'): action = EDIT_CUT; break;
    case CTRL_KEY('V'): action = EDIT_PASTE; break;
    default:
        if (key != TAB_KEY && (key < 32 || key > 255))
            return 1;
        return editText(EDIT_TYPE, key, range);
    }
    return editText(action, 0, range);
}

/* Each iteration paints the result of the previous command, reads a key,
 * then dispatches it. Painting waits while more keys are ready, so a held key
 * never runs ahead of the display. The limit keeps slow commands visible.
 * Selection and confirmation persist across iterations. */
void editorLoop(help_page showHelp, int height, int width)
{
    const editor_state *doc = editorState();
    int c, movement, confirm = 0, ok, plain, line, rows, skipped = 0;
    help = showHelp;
    memset(&view, 0, sizeof(view));
    view.height = height;
    view.width = width;
    editorMessage(HELP_HINT);
    for (;;) {
        if (!screenKeyWaiting() || ++skipped > 10) {
            editorRefreshScreen(&view);
            view.moved = 1;
            view.changed = -1;
            skipped = 0;
        }
        c = editorReadKey();
        movement = c & ~SELECT_KEY;
        if (movement != ARROW_UP && movement != ARROW_DOWN && movement != PAGE_UP &&
            movement != PAGE_DOWN)
            view.goal = 0;
        /* Overwrite consent applies only to the immediately repeated Save. */
        if (c != CTRL_KEY('S'))
            cancelOverwrite();
        if (c == CTRL_KEY('Q')) {
            if (!doc->dirty || confirm)
                return;
            editorMessage("Unsaved changes. Press Ctrl-Q again to discard.");
            confirm = 1;
            continue;
        }
        confirm = 0;
        ok = 1;
        /* Any other command may change the text or its highlighting. */
        plain = view.moved && !doc->marked;
        view.moved = 0;
        if (c & SELECT_KEY) {
            if (!doc->marked)
                editorMark(1);
            editorMoveCursor(&view, c & ~SELECT_KEY);
            continue;
        }
        switch (c) {
        case MARK_KEY:
            editorMark(!doc->marked);
            editorMessage(doc->marked ? "Select with movement keys." : "Selection cleared.");
            break;
        case CTRL_KEY('C'):
            ok = copySelection(selected());
            if (ok && LATCH_SELECTION)
                editorMark(0);
            break;
        case CTRL_KEY('G'):
            goToLine();
            break;
        case CTRL_KEY('W'):
        case CTRL_KEY('R'):
        case CTRL_KEY('T'):
            ok = editorReplace(c == CTRL_KEY('T') || search_folded, c == CTRL_KEY('W'));
            break;
        case UNDO_KEY:
            ok = undoEdit();
            break;
        case ESC_KEY:
            editorMark(0);
            break;
        case HELP_KEY:
            help(view.height);
            break;
        case CTRL_KEY('O'):
            openDocument();
            break;
        case CTRL_KEY('N'):
        case CTRL_KEY('P'):
            repeatFind(c == CTRL_KEY('N') ? 1 : -1);
            break;
        case CTRL_KEY('A'):
        case CTRL_KEY('S'):
            saveDocument(c == CTRL_KEY('A'));
            break;
        case CTRL_KEY('F'):
        case CTRL_KEY('D'):
            editorFind(c == CTRL_KEY('D') || search_folded);
            break;
        case ARROW_LEFT: case ARROW_RIGHT:
        case ARROW_UP: case ARROW_DOWN:
        case HOME_KEY: case END_KEY:
        case PAGE_UP: case PAGE_DOWN:
        case WORD_LEFT: case WORD_RIGHT:
            if (!LATCH_SELECTION)
                editorMark(0);
            editorMoveCursor(&view, c);
            view.moved = plain;
            break;
        default:
            line = doc->cy;
            rows = editorRows();
            ok = applyEdit(c, selected());
            /* With no selection and the same lines, only this one changed. */
            view.moved = plain && rows == editorRows() && line == doc->cy &&
                         (view.changed < 0 || view.changed == line);
            view.changed = line;
        }
        if (!ok)
            editorMessage("Edit refused. Line limit or insufficient memory.");
    }
}
