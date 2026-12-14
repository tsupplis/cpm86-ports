#ifndef FILES_H
#define FILES_H

#include "tree.h"

#define NAME_LEN 18

/* One active document. Only successful native reads and writes replace
 * the working filename and version. NULL means success. */
const char *active_name(void);
const char *open_outline(Tree *tree, const char *name);
const char *write_outline(const Tree *tree, const char *name, int plain);

#endif
