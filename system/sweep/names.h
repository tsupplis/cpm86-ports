#ifndef NAMES_H
#define NAMES_H

/* User-facing area numbers are zero based. The disk backend translates these
 * coordinates into Aztec paths and BDOS drive and user conventions. */
typedef struct {
    int drive, user;
} Area;

#define NAME_LEN 13
#define PATH_LEN 20
int parse_spec(const char *text, Area base, Area *area, char *pattern);
int valid_name(const char *text, int wild);
int name_matches(const char *name, const char *pattern);
int name_decode(const unsigned char *entry, char *out);
void name_search_mask(const char *pattern, char *out);
#endif
