#ifndef FILES_H
#define FILES_H

#include "tree.h"

#define NAME_LEN 18

/* One active document. Only successful native reads and writes replace
 * the working filename and version. NULL means success. */
const char *active_name(void);
const char *open_outline(Tree *tree, const char *name);
/* A NULL name saves the active outline. Explicit names must be new.
 * On success a cleanup warning may name a retained backup. Diagnostics
 * are borrowed until the next write. */
const char *write_outline(const Tree *tree, const char *name, int plain,
                          const char **warning);

#endif
