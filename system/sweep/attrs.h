#ifndef ATTRS_H
#define ATTRS_H
/* The type-field flags have CP/M polarity (ARCHIVED means backed up).
 * Bits 4..7 carry CP/M user attributes F1'..F4'. */
#define ATTR_RO 1
#define ATTR_SYS 2
#define ATTR_ARCHIVED 4
#define ATTR_HIDDEN 8

/* A nonnegative result is the live attribute set, including zero.
 * ABSENT and ERROR are distinct from an ordinary file with no flags. */
#define ATTR_ABSENT (-1)
#define ATTR_ERROR (-2)
int attrs_read(const char *path);
int attrs_supported(const char *target, int flags);
int attrs_write(const char *path, int flags);
#endif
