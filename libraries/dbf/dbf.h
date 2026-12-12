#ifndef DBF_H
#define DBF_H

typedef struct dbf dbf_t;
typedef struct dbf_field {
    char name[11];             /* Up to ten bytes plus NUL. */
    char type;                 /* C, N, D or L */
    unsigned char width, decimals;
} dbf_field_t;

/* Open/create set *out to NULL on failure. All status calls return one
 * of these codes. One handle owns one current record and its schema. */
#define DBF_OK       0
#define DBF_IO      -1
#define DBF_FORMAT  -2
#define DBF_TYPE    -3
#define DBF_RANGE   -4
#define DBF_MEMORY  -5
#define DBF_RDONLY  -6

#ifdef __STDC__
#define DBF_ARGS(x) x
#else
#define DBF_ARGS(x) ()
#endif
int dbf_open DBF_ARGS((dbf_t **out, const char *path, int writable));
int dbf_create DBF_ARGS((dbf_t **out, const char *path,
                         const dbf_field_t *fields, int count));
int dbf_close DBF_ARGS((dbf_t *db));
long dbf_count DBF_ARGS((const dbf_t *db));
int dbf_fields DBF_ARGS((const dbf_t *db));
const dbf_field_t *dbf_field DBF_ARGS((const dbf_t *db, int field));
/* Load or blank the current record. Saving at dbf_count(db) appends it. */
int dbf_load DBF_ARGS((dbf_t *db, long record));
void dbf_blank DBF_ARGS((dbf_t *db));
int dbf_save DBF_ARGS((dbf_t *db, long record));
int dbf_deleted DBF_ARGS((const dbf_t *db));
int dbf_delete DBF_ARGS((dbf_t *db, int deleted));
/* Get copies the complete fixed-width field plus NUL. Put pads short
 * strings, right-aligning numeric values; an empty string writes blanks. */
int dbf_get DBF_ARGS((const dbf_t *db, int field, char *out, int capacity));
int dbf_put DBF_ARGS((dbf_t *db, int field, const char *text));
#undef DBF_ARGS
#endif
