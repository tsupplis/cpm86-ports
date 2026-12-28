/* EDIX startup and built-in keyboard help.
 * Derived from Kilo. Copyright (c) 2016 Salvatore Sanfilippo.
 * Copyright (c) 2026 tsupplis. See LICENSE.md. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include "fsave.h"
#include "screen.h"

#include "editor.h"

static const char helpTitle[] = "EDIX Help";

/* The DOS console also supports 40 columns. Keep one copy of each
 * shared binding so the compact list and the grouped page agree. */
static const char homeEnd[] = "Home / End      Line start / end";
static const char goLine[] = "Ctrl-G          Go to line";
static const char wordKeys[] = "Ctrl-Left/Right Prev/next word (BIOS)";
static const char pageDown[] = "Ctrl-J          Page down";
static const char insertMode[] = "Ins / Ctrl-K    Insert / overwrite";
static const char splitLine[] = "Enter           Split line";
static const char deleteKeys[] = "Backspace / Del Delete left / at cursor";
static const char clipboard[] = "Ctrl-C / X / V  Copy / cut / paste";
static const char undoKey[] = "Ctrl-Z          Undo (five edits)";
static const char findText[] = "Ctrl-F          Find and select a match";
static const char browseHits[] = "  Arrows        Visit each match";
static const char nextHit[] = "Ctrl-N / Ctrl-P Next / previous match";
static const char replaceText[] = "Ctrl-R          Replace all";
static const char reviewChanges[] = "Ctrl-W          Review each replacement";
static const char toggleCase[] = "  Ctrl-S        Toggle case in pattern";
static const char cancelSearch[] = "  Esc / Ctrl-Q  Cancel search or review";
static const char openFile[] = "Ctrl-O          Open file";
static const char helpKeys[] = "F1 / Ctrl-L     Help";
static const char quitEditor[] = "Ctrl-Q          Quit (twice if unsaved)";

/* Height counts document rows. Clear any unused rows and the status
 * line, leaving the last application row for the return hint. */
static void finishHelp(int row, int height)
{
    const char *hint = "F1 or Esc to return";
    int key;

    while (row <= height)
        screenLine(row++, "", 0, 7, 0, 0);
    screenLine(row, hint, strlen(hint), 0x70, 0, 0);
    screenCursor(row, 0);
    do {
        key = editorReadKey();
    } while (key != ESC_KEY && key != HELP_KEY);
}

static void compactHelp(int height)
{
    static const char *lines[] = {
        "Up/Down  Wrapped row   PgUp/PgDn  Page",
        homeEnd,
        goLine,
        wordKeys,
        pageDown,
        insertMode,
        splitLine,
        deleteKeys,
        "Ctrl-B then move  Select, Esc clears",
        clipboard,
        undoKey,
        findText,
        browseHits,
        nextHit,
        replaceText,
        reviewChanges,
        "Ctrl-D / Ctrl-T Find/replace, any case",
        toggleCase,
        cancelSearch,
        helpKeys,
        openFile,
        "Ctrl-S / Ctrl-A Save / save as",
        quitEditor
    };
    unsigned i;

    screenLine(0, helpTitle, strlen(helpTitle), 0x70, 0, 0);
    for (i = 0; i < sizeof(lines) / sizeof(lines[0]); ++i)
        screenLine(i + 1, lines[i], strlen(lines[i]), 7, 0, 0);
    finishHelp(i + 1, height);
}

static void wideHelp(int height)
{
    static const char *lines[][2] = {
        {"MOVEMENT",                                  "FIND"},
        {"Up / Down       Move by wrapped row",       findText},
        {"PgUp / PgDn     Page up / down",            "Ctrl-D          Find ignoring case"},
        {pageDown,                                    nextHit},
        {homeEnd,                                     browseHits},
        {goLine,                                      "  Enter         Accept current match"},
        {"Alt-B / Alt-F   Prev/next word (CP/M)",     toggleCase},
        {wordKeys,                                    cancelSearch},
        {"",                                          ""},
        {"EDITING",                                   "REPLACE"},
        {insertMode,                                  replaceText},
        {splitLine,                                   "Ctrl-T          Replace all, any case"},
        {deleteKeys,                                  reviewChanges},
        {undoKey,                                     "  Y / N / A     Replace / skip / all"},
        {"Tab             Insert a tab",              "  Esc / Ctrl-Q  Discard entire review"},
        {"",                                          ""},
        {"SELECTION",                                 "FILES AND HELP"},
        {"Ctrl-B then move  Select text",             openFile},
        {clipboard,                                   "Ctrl-S          Save"},
        {"Esc or Ctrl-B   Clear selection",           "Ctrl-A          Save as"},
        {"",                                          quitEditor},
        {"",                                          helpKeys}
    };
    char line[81];
    unsigned i;

    /* Reserve one space before each column. Precision limits each cell
     * to 39 bytes and screenLine clears the rest of the row. */
    screenLine(0, helpTitle, strlen(helpTitle), 0x70, 0, 0);
    for (i = 0; i < sizeof(lines) / sizeof(lines[0]); ++i) {
        sprintf(line, " %-39.39s %.39s", lines[i][0], lines[i][1]);
        screenLine(i + 1, line, strlen(line), 7, 0, 0);
    }
    finishHelp(i + 1, height);
}

/* Load before taking over the screen so startup errors go to the console.
 * Once the screen is open, main owns cleanup after the command loop exits. */
int main(int argc, char **argv)
{
    int height, width;
    if (argc == 2 && !strcmp(argv[1], "/?")) {
        puts("EDIX [filename]    F1 help, Ctrl-S save, Ctrl-Q quit.");
        return 0;
    }
    if (argc > 2 || (argc == 2 && !validName(argv[1]))) {
        fputs("EDIX: Invalid parameter.\n", stderr);
        return 1;
    }
    if (!editorOpen(argc == 2 ? argv[1] : "", 1)) {
        fputs("EDIX: Cannot load complete text file.\n", stderr);
        return 1;
    }
    if (!screenOpen(&height, &width)) {
        fputs("EDIX: PC text console required.\n", stderr);
        return 1;
    }
    editorLoop(width == 40 ? compactHelp : wideHelp, height, width);
    screenClose();
    return 0;
}
