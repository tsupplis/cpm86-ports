#ifndef FILES_H
#define FILES_H
#include "entries.h"

#define NAME_LEN 18

/* Only a successful native read or save establishes the working file.
 * A NULL filename replaces that version. Explicit names must be unused.
 * A non-NULL date requests a plain daily export. Diagnostics are borrowed. */
const char *active_name(void);
const char *open_book(book_t *book, const char *name);
const char *write_book(const book_t *book, const char *name, const date_t *day,
                       const char **warning);
#endif
