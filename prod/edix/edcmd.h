/* Keyboard commands and the interactive loop. */
#ifndef EDCMD_H
#define EDCMD_H
#include "edcore.h"

/* Startup supplies the modal F1 page for both editing and prompts. */
typedef void (*help_page)(int height);
void editorLoop(help_page help, int height, int width);
/* Map an editing key to editText. Keys without an edit are accepted and
 * ignored. Return zero if the edit was refused. */
int applyEdit(int key, selection range);
#endif
