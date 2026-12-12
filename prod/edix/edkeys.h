#ifndef EDKEYS_H
#define EDKEYS_H
#include "screen.h"

/* Console backends supply ASCII bytes or decoded extended keys. */
int screenReadKey(void);
int editorScanKey(int scan);
#endif
