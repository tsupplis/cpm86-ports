#ifndef STORED_H
#define STORED_H
/* Nonzero when a name read from an archive can be created as one file in
 * the current directory. Creating a name with wildcards first deletes
 * every file that it matches. CP/M may ignore bit 7, so names with it are
 * refused too. */
int stored_name_ok(const char *name);
/* The part of a name after its user area, drive and path. */
char *name_part(const char *name);
#endif
