/* EDIX for CP/M-86, derived from Kilo and the MS-DOS EDIT port.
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
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include "fsave.h"
#include "screen.h"

#include "editor.h"

/* Two aligned columns (16-character keys) that fit the 40-column display.
   The caller redraws its own view. */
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
                                  "  Ctrl-G/Q      Cancel prompt; Ctrl-L help",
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
    line = "Esc or Ctrl-G to return";
    screenLine(row, line, strlen(line), 0x70, 0, 0);
    screenCursor(row, 0);
    do {
        key = editorReadKey();
    } while (key != 27 && key != HELP_KEY);
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "/?")) {
        puts("EDIX [filename]    Ctrl-G help, Ctrl-S save, Ctrl-Q quit.");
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
