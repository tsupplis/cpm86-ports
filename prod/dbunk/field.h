#ifndef DBUNK_FIELD_H
#define DBUNK_FIELD_H

#include "dbf.h"

/* Read a fixed-width field, accepting only trailing space/NUL padding.
 * Embedded NULs would give display, predicates and indexes different keys. */
int field_read(dbf_t *db, int field, char *out, int capacity);
/* out must hold 256 bytes. Input is a literal without DBF padding. */
int field_value(const dbf_field_t *field, const char *text, char *out);

#endif
