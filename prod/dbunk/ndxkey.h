#ifndef DBUNK_NDXKEY_H
#define DBUNK_NDXKEY_H

#include "dbf.h"

/* Convert validated command literals and fixed-width DBF values to the
 * same NDX representation. A numeric key may represent several literals. */
int key_literal(const dbf_field_t *field, const char *text, char *key,
                char *canonical);
int key_record(dbf_t *db, int field, char *key, char *canonical);
#endif
