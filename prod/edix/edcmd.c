/* Interactive commands, prompts and document switching.
 * Derived from Kilo. Copyright (c) 2016 Salvatore Sanfilippo.
 * Copyright (c) 2026 tsupplis. See LICENSE.md. */

#include <stdio.h>
#include <string.h>
#include "editor.h"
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
 * entry position and viewport for cancellation or a miss. Only acceptance
 * turns a successful preview into the profile's persistent result. */
static void editorFind(int folded)
{
    const editor_state *doc = editorState();
    char query[PROMPT_LIMIT + 1];
    int len = 0, x = doc->cx, y = doc->cy, row, col, step, c;
    screen_row top;
    unsigned char fold[256];
    selection origin;
    int marked = doc->marked;
    origin = selected();
    top = view.top;
    editorMark(0);
    if (folded)
        caseTable(fold);
    query[0] = 0;
    for (;;) {
        showPrompt(folded ? "Find (ignore case): " : FIND_EXACT_LABEL, query, len);
        c = readSearchKey();
        if (c == HELP_KEY) {
            help(view.height);
            continue;
        }
        if (c == ENTER_KEY && !len && SEARCH_SELECTS_MATCH && *last_query) {
            strcpy(query, last_query);
            len = strlen(query);
            view.matchlen = findOccurrence(query, folded ? fold : NULL, origin.y, origin.x + marked, 1)
                             ? len
                             : 0;
        }
        if (c == ESC_KEY || c == ENTER_KEY) {
            if (c == ENTER_KEY && len) {
                strcpy(last_query, query);
                last_folded = folded;
            }
            editorMessage(c == ENTER_KEY && len && !view.matchlen ? "Text not found." : "");
            break;
        }
        row = SEARCH_SELECTS_MATCH ? origin.y : y;
        col = SEARCH_SELECTS_MATCH ? origin.x + marked : x;
        step = 1;
        if (c == CTRL_KEY('S')) {
            search_folded = folded = !folded;
            if (folded)
                caseTable(fold);
        } else if (c == ARROW_UP || c == ARROW_LEFT || c == ARROW_DOWN || c == ARROW_RIGHT ||
                   c == CTRL_KEY('N') || c == CTRL_KEY('P')) {
            step = c == ARROW_UP || c == ARROW_LEFT || c == CTRL_KEY('P') ? -1 : 1;
            if (view.matchlen) {
                row = doc->cy;
                col = doc->cx + step;
            }
        } else {
            if (c == BACKSPACE_KEY && len)
                len--;
            else if (c == TAB_KEY || (c >= 32 && c <= 255)) {
                if (len == PROMPT_LIMIT) {
                    rejectLongPrompt(PROMPT_LIMIT, 1);
                    break;
                }
                query[len++] = (char)c;
            } else
                continue;
            query[len] = 0;
        }
        view.matchlen = len && findOccurrence(query, folded ? fold : NULL, row, col, step) ? len : 0;
    }
    if (c != ENTER_KEY || !view.matchlen) {
        if (marked) {
            editorPlace(doc->ay, doc->ax);
            editorMark(1);
        }
        editorPlace(y, x);
        view.top = top;
    } else {
        acceptMatch(len);
    }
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
    if (!textPrompt(label, name, FS_NAME - 1, NAME_FIELD, NULL))
        return 0;
    if (!validName(name)) {
        editorMessage("Invalid filename.");
        return 0;
    }
    return 1;
}

static void openDocument(void)
{
    char name[FS_NAME];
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
        editorMessage("Cannot load complete text file.");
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
    char name[FS_NAME], notice[160];
    const char *prompt = "Save as: ";
    int status;
    if (!choose_name && *doc->filename) {
        status = editorSave();
        if (overwritePending())
            overwriteNotice(doc->message, " Ctrl-S replaces.");
        if (status != SAVE_OTHER_NAME)
            return;
        prompt = "Path not found. Save as: ";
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
        prompt = "Path not found. Save as: ";
    }
}

/* Each iteration paints the result of the previous command, reads a key,
 * then dispatches it. Selection and confirmation persist across iterations. */
void editorLoop(help_page showHelp, int height, int width)
{
    const editor_state *doc = editorState();
    int c, movement, confirm = 0, ok;
    selection s;
    help = showHelp;
    memset(&view, 0, sizeof(view));
    view.height = height;
    view.width = width;
    editorMessage(HELP_HINT);
    for (;;) {
        editorRefreshScreen(&view);
        c = editorReadKey();
        movement = c & ~SELECT_KEY;
        if (movement != ARROW_UP && movement != ARROW_DOWN && movement != PAGE_UP &&
            movement != PAGE_DOWN)
            view.goal = 0;
        /* Overwrite consent applies only to the immediately repeated Save.
         * editorSave rechecks the observed version even on that retry. */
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
        s = selected();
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
            ok = copySelection(s);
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
        case CTRL_KEY('K'):
        case INSERT_KEY:
            ok = applyEdit(INSERT_KEY, s);
            break;
        case UNDO_KEY:
            ok = undoEdit();
            break;
        case BACKSPACE_KEY:
        case ENTER_KEY:
        case CTRL_KEY('V'):
        case CTRL_KEY('X'):
        case DEL_KEY:
            ok = applyEdit(c, s);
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
        default:
            if (c >= ARROW_LEFT) {
                if (!LATCH_SELECTION)
                    editorMark(0);
                editorMoveCursor(&view, c);
            } else if (c == TAB_KEY || (c >= 32 && c <= 255))
                ok = applyEdit(c, s);
        }
        if (!ok)
            editorMessage("Edit refused. Line limit or insufficient memory.");
    }
}
