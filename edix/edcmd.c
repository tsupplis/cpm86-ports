/* Portable editing core derived from Kilo and MS-DOS EDIT.
 *
 * -----------------------------------------------------------------------
 *
 * Copyright (C) 2016 Salvatore Sanfilippo <antirez at gmail dot com>
 *
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *
 *  *  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 *
 *  *  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "screen.h"
#include "profile.h"
#define PROMPT_LIMIT 64

/* Consume the rest of an overlong field inside the prompt. A pasted
 * suffix must never be interpreted as editor commands or document text. */
static void rejectLongPrompt(int limit, int search_prompt)
{
    int key;
    sprintf(E.message, "%d-byte limit. Enter or Esc to cancel.", limit);
    editorRefreshScreen();
    do {
        key = search_prompt ? editorReadSearchKey() : editorReadKey();
    } while (key != 13 && key != 27);
    sprintf(E.message, "Input exceeds %d bytes. Cancelled.", limit);
}

static char last_query[PROMPT_LIMIT + 1];
static int last_folded;

/* A selected match keeps its byte start in the anchor and its end at the
 * insertion cursor. Repeat from the start so overlapping hits stay reachable. */
static void acceptMatch(int length)
{
    if (SEARCH_SELECTS_MATCH) {
        E.marked = 1;
        E.ay = E.cy;
        E.ax = E.cx;
        E.cx += length;
    }
}

static int search_folded = SEARCH_DEFAULT_FOLDED;

static void repeatFind(int direction)
{
    unsigned char fold[256];
    selection start;
    int row = E.cy, col = E.cx;
    start = selected();
    if (!*last_query) {
        strcpy(E.message, "Use Ctrl-F to enter search text.");
        return;
    }
    if (SEARCH_SELECTS_MATCH) {
        row = start.y;
        col = start.x;
    }
    if (last_folded)
        caseTable(fold);
    E.marked = 0;
    if (!findOccurrence(last_query, last_folded ? fold : NULL, row, col + direction, direction)) {
        strcpy(E.message, "Text not found.");
        return;
    }
    strcpy(E.message, last_query);
    acceptMatch(strlen(last_query));
}

/* Keep the most recently typed bytes in view, including on 40-column DOS. */
static void showPrompt(const char *label, const char *text, int length)
{
    int visible = E.width - (int)strlen(label) - 1;
    sprintf(E.message, "%s%s", label, text + (length > visible ? length - visible : 0));
    editorRefreshScreen();
}

static void editorFind(int folded)
{
    char query[PROMPT_LIMIT + 1];
    int len = 0, x = E.cx, y = E.cy, row, col, step, c;
    screen_row top;
    unsigned char fold[256];
    selection origin;
    int marked = E.marked;
    origin = selected();
    top = E.top;
    E.marked = 0;
    if (folded)
        caseTable(fold);
    query[0] = 0;
    for (;;) {
        showPrompt(folded ? "Find (ignore case): " : FIND_EXACT_LABEL, query, len);
        c = editorReadSearchKey();
        if (c == HELP_KEY) {
            editorHelp();
            continue;
        }
        if (c == 13 && !len && SEARCH_SELECTS_MATCH && *last_query) {
            strcpy(query, last_query);
            len = strlen(query);
            E.matchlen = findOccurrence(query, folded ? fold : NULL, origin.y, origin.x + marked, 1)
                             ? len
                             : 0;
        }
        if (c == 27 || c == 13) {
            if (c == 13 && len) {
                strcpy(last_query, query);
                last_folded = folded;
            }
            strcpy(E.message, c == 13 && len && !E.matchlen ? "Text not found." : "");
            break;
        }
        row = SEARCH_SELECTS_MATCH ? origin.y : y;
        col = SEARCH_SELECTS_MATCH ? origin.x + marked : x;
        step = 1;
        if (c == TOGGLE_CASE) {
            search_folded = folded = !folded;
            if (folded)
                caseTable(fold);
        } else if (c == ARROW_UP || c == ARROW_LEFT || c == ARROW_DOWN || c == ARROW_RIGHT) {
            step = c == ARROW_UP || c == ARROW_LEFT ? -1 : 1;
            if (E.matchlen) {
                row = E.cy;
                col = E.cx + step;
            }
        } else {
            if (c == 8 && len)
                len--;
            else if (c == 9 || (c >= 32 && c <= 255)) {
                if (len == PROMPT_LIMIT) {
                    rejectLongPrompt(PROMPT_LIMIT, 1);
                    break;
                }
                query[len++] = (char)c;
            } else
                continue;
            query[len] = 0;
        }
        E.matchlen = len && findOccurrence(query, folded ? fold : NULL, row, col, step) ? len : 0;
    }
    if (c != 13 || !E.matchlen) {
        E.cx = x;
        E.cy = y;
        E.top = top;
        E.marked = SEARCH_SELECTS_MATCH && marked;
    } else {
        acceptMatch(len);
    }
    E.matchlen = 0;
}

enum prompt_kind { NAME_FIELD, PATTERN_FIELD, REPLACEMENT_FIELD };

/* Only the pattern field owns the case toggle. Both search fields accept
 * literal tabs and use the same cancel/help bindings. */
static int textPrompt(const char *label, char *text, int limit, enum prompt_kind kind, int *folded)
{
    int key, len = 0;
    const char *caption;
    for (;;) {
        text[len] = 0;
        caption = label;
        if (kind == PATTERN_FIELD)
            caption = *folded ? "Replace all (ignore case): " : REPLACE_EXACT_LABEL;
        showPrompt(caption, text, len);
        key = kind != NAME_FIELD ? editorReadSearchKey() : editorReadKey();
        if (key == TOGGLE_CASE && kind == PATTERN_FIELD) {
            search_folded = *folded = !*folded;
            continue;
        }
        if (key == 27 || key == 13) {
            if (key == 13)
                return 1;
            strcpy(E.message, "Cancelled.");
            return 0;
        }
        if (key == HELP_KEY)
            editorHelp();
        else if (key == 8 && len)
            --len;
        else if ((kind != NAME_FIELD && key == 9) || (key >= 32 && key <= 255)) {
            if (len == limit) {
                rejectLongPrompt(limit, kind != NAME_FIELD);
                return 0;
            }
            text[len++] = (char)key;
        }
    }
}

static int editorReplace(int folded)
{
    char from[PROMPT_LIMIT + 1], to[PROMPT_LIMIT + 1];
    unsigned char table[256];
    if (!textPrompt(NULL, from, PROMPT_LIMIT, PATTERN_FIELD, &folded))
        return 1;
    if (!*from) {
        strcpy(E.message, "Replace cancelled.");
        return 1;
    }
    if (!textPrompt("With: ", to, PROMPT_LIMIT, REPLACEMENT_FIELD, NULL))
        return 1;
    if (folded)
        caseTable(table);
    return replaceAll(from, to, folded ? table : NULL);
}

static int promptName(const char *label, char *name)
{
    if (!textPrompt(label, name, FS_NAME - 1, NAME_FIELD, NULL))
        return 0;
    if (!validName(name)) {
        strcpy(E.message, "Invalid filename.");
        return 0;
    }
    return 1;
}

/* Keep the current document and its undo records until the new file has
 * loaded in full. The clipboard belongs to the editor across opens. */
static void openDocument(void)
{
    editor_state old;
    char name[FS_NAME];
    int key;
    if (!promptName("Open: ", name))
        return;
    if (E.dirty) {
        strcpy(E.message, "Discard changes and open? Y/N");
        editorRefreshScreen();
        key = editorReadKey();
        if (key != 'Y' && key != 'y') {
            strcpy(E.message, "Open cancelled.");
            return;
        }
    }
    old = E;
    memset(&E, 0, sizeof(E));
    if (!editorOpen(name, 0)) {
        freeRows(&E);
        E = old;
        strcpy(E.message, "Cannot load complete text file.");
        return;
    }
    changedFrom(0, 0);
    E.height = old.height;
    E.width = old.width;
    freeRows(&old);
    forgetHistory();
}

/* Preserve the current name and disk fingerprint until the alternate
 * destination is committed. Esc also cancels after a missing directory. */
static int saveDocument(int choose_name)
{
    char name[FS_NAME], original[FS_NAME];
    const char *prompt = "Save as: ";
    file_stamp saved;
    int status, notice_length;
    if (!choose_name && *E.filename) {
        status = editorSave();
        if (E.confirm_save)
            strcat(E.message, " Ctrl-S replaces.");
        if (status != SAVE_OTHER_NAME)
            return status;
        prompt = "Path not found. Save as: ";
    }
    saved = E.saved;
    strcpy(original, E.filename);
    while (promptName(prompt, name)) {
        strcpy(E.filename, name);
        E.saved.size = -1;
        do {
            status = editorSave();
            if (status == 1)
                return 1;
            if (E.confirm_save) {
                /* Keep the adapter's recovery notice through cancellation. */
                notice_length = strlen(E.message);
                strcat(E.message, " Ctrl-S replaces.");
                editorRefreshScreen();
                if (editorReadKey() != 19) {
                    E.confirm_save = 0;
                    strcpy(E.message + notice_length, " Save cancelled.");
                }
            }
        } while (E.confirm_save);
        strcpy(E.filename, original);
        E.saved = saved;
        if (status != SAVE_OTHER_NAME)
            break;
        prompt = "Path not found. Save as: ";
    }
    return 0;
}

void editorLoop(void)
{
    int c, movement, confirm = 0, ok, was_dirty;
    selection s;
    strcpy(E.message, HELP_HINT);
    for (;;) {
        editorRefreshScreen();
        c = editorReadKey();
        movement = c & ~SELECT_KEY;
        if (movement != ARROW_UP && movement != ARROW_DOWN && movement != PAGE_UP &&
            movement != PAGE_DOWN)
            E.goal = 0;
        if (c != CTRL_KEY('S'))
            E.confirm_save = 0;
        if (c == CTRL_KEY('Q')) {
            if (!E.dirty || confirm)
                return;
            strcpy(E.message, "Unsaved changes. Press Ctrl-Q again to discard.");
            confirm = 1;
            continue;
        }
        confirm = 0;
        ok = 1;
        s = selected();
        if (c & SELECT_KEY) {
            if (!E.marked) {
                E.ax = E.cx;
                E.ay = E.cy;
                E.marked = 1;
            }
            editorMoveCursor(c & ~SELECT_KEY);
            continue;
        }
        switch (c) {
        case MARK_KEY:
            E.marked = !E.marked;
            E.ax = E.cx;
            E.ay = E.cy;
            strcpy(E.message, E.marked ? "Select with movement keys." : "Selection cleared.");
            break;
        case CTRL_KEY('C'):
            ok = copySelection(s);
            if (ok && LATCH_SELECTION)
                E.marked = 0;
            break;
        case CTRL_KEY('R'):
        case REPLACE_FOLDED:
            ok = editorReplace(c == REPLACE_FOLDED || search_folded);
            break;
        case UNDO_KEY:
            ok = undoEdit();
            break;
        case 8:
        case 13:
        case CTRL_KEY('V'):
        case CTRL_KEY('X'):
        case DEL_KEY:
            ok = applyEdit(c, s);
            break;
        case 27:
            E.marked = 0;
            break;
        case HELP_KEY:
            editorHelp();
            break;
        case CTRL_KEY('O'):
            openDocument();
            break;
        case FIND_NEXT:
        case FIND_PREV:
            repeatFind(c == FIND_NEXT ? 1 : -1);
            break;
        case SAVE_AS:
        case CTRL_KEY('S'):
            was_dirty = E.dirty;
            if (saveDocument(c == SAVE_AS) && was_dirty) {
                /* Earlier undo positions now differ from the saved file. */
                markHistoryDirty();
            }
            break;
        case CTRL_KEY('F'):
        case FIND_FOLDED:
            editorFind(c == FIND_FOLDED || search_folded);
            break;
        default:
            if (c >= ARROW_LEFT) {
                if (!LATCH_SELECTION)
                    E.marked = 0;
                editorMoveCursor(c);
            } else if (c == 9 || (c >= 32 && c <= 255))
                ok = applyEdit(c, s);
        }
        if (!ok)
            strcpy(E.message, "Edit refused. Line limit or insufficient memory.");
    }
}
