/* CP/M-86 startup and built-in keyboard help.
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

/* Use exactly the 24 application rows: one title, 22 bindings and a
 * footer. The caller redraws the document or prompt after Help returns. */
void editorHelp(void)
{
    static const char *lines[] = {"EDIX Help",
                                  "Up / Down       Move one display row",
                                  "Home / End      Line start / end",
                                  "PgUp / PgDn     Move one screen",
                                  "Enter           Split line",
                                  "Backspace / DEL Delete left",
                                  "Ctrl-B + move   Select text",
                                  "Esc             Clear selection",
                                  "Ctrl-C / Ctrl-X Copy / cut selection",
                                  "Ctrl-V          Paste over selection",
                                  "Ctrl-U          Undo (five edits)",
                                  "Ctrl-F          Find and select a match",
                                  "  Ctrl-S        Toggle exact / ignore case",
                                  "  Arrows        Visit each match",
                                  "  Enter         Accept (empty reuses last)",
                                  "Ctrl-N / Ctrl-P Next / previous match",
                                  "Ctrl-R          Replace all",
                                  "  Ctrl-G/Q      Cancel prompt; F1 help",
                                  "Ctrl-O          Open file",
                                  "Ctrl-S          Save",
                                  "Ctrl-A          Save as",
                                  "Ctrl-Q          Quit (twice if unsaved)",
                                  "Ctrl-E          Delete at cursor"};
    int row, key;
    const char *line;
    for (row = 0; row < E.height + 1; ++row) {
        line = (unsigned)row < sizeof(lines) / sizeof(lines[0]) ? lines[row] : (const char *)"";
        screenLine(row, line, strlen(line), row == 0 ? 0x70 : 7, 0, 0);
    }
    line = "F1 or Esc to return";
    screenLine(row, line, strlen(line), 0x70, 0, 0);
    screenCursor(row, 0);
    do {
        key = editorReadKey();
    } while (key != ESC_KEY && key != HELP_KEY);
}

/* Load before taking over the screen so startup errors go to the console.
 * Once the screen is open, main owns cleanup after the command loop exits. */
int main(int argc, char **argv)
{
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
    if (!screenOpen(&E.height, &E.width)) {
        fputs("EDIX: PC text console required.\n", stderr);
        return 1;
    }
    editorLoop();
    screenClose();
    return 0;
}
