/* Adapted from Shapelib dbfopen.c, Copyright (c) 1999 Frank Warmerdam
 * and (c) 2012-2024 Even Rouault. MIT license, see LICENSE.md. */
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include "dbf.h"

typedef unsigned char byte;
#define MAX_FIELDS 128
#define MAX_RECORD 4000
#define LAST_POS 8388607L /* Aztec lseek wraps beyond it on CP/M-86 */

typedef struct column {
    dbf_field_t spec;
    int offset;
} column_t;

struct dbf {
    int fd, writable, nfield, header, width, loaded;
    long count;
    column_t *col;
    char *row;
};

static int word(p)
const byte *p;
{
    return p[0] | ((unsigned)p[1] << 8);
}

static void encode(p, n, value)
byte *p;
int n;
long value;
{
    while (n--) {
        *p++ = (byte)value;
        value >>= 8;
    }
}

static dbf_t *allocdb(n)
int n;
{
    dbf_t *db = (dbf_t *)calloc(1, sizeof(dbf_t));
    if (db) {
        db->fd = -1;
        db->col = (column_t *)calloc(n, sizeof(column_t));
        if (!db->col) {
            free(db);
            return 0;
        }
        db->nfield = n;
        db->header = 33 + 32 * n;
        db->width = 1; /* Byte zero holds the deletion marker. */
    }
    return db;
}

int dbf_close(db)
dbf_t *db;
{
    int result = DBF_OK;
    if (db) {
        if (db->fd >= 0 && close(db->fd) < 0)
            result = DBF_IO;
        free(db->col);
        if (db->row)
            free(db->row);
        free(db);
    }
    return result;
}

static int column(db, i, f)
dbf_t *db;
int i;
const dbf_field_t *f;
{
    int w = f->width, d = f->decimals;
    int len = 0;
    while (len < sizeof(f->name) && f->name[len])
        ++len;
    if (!len || len == sizeof(f->name) || !w || w + db->width > MAX_RECORD)
        return DBF_RANGE;
    switch (f->type) {
    case 'C':
        if (w > 254 || d)
            return DBF_FORMAT;
        break;
    case 'N':
        if (w > 20 || (d && d + 2 > w))
            return DBF_FORMAT;
        break;
    case 'L':
        if (w != 1 || d)
            return DBF_FORMAT;
        break;
    case 'D':
        if (w != 8 || d)
            return DBF_FORMAT;
        break;
    default:
        return DBF_TYPE;
    }
    db->col[i].spec = *f;
    db->col[i].offset = db->width;
    db->width += w;
    return DBF_OK;
}

/* Seek explicitly for every record operation. Physical CP/M EOF can
 * include record padding; the DBF header owns the logical record count. */
static int position(db, off)
dbf_t *db;
long off;
{
    return lseek(db->fd, off, 0) == off;
}

/* During open, a short read is a truncated table. A failed read is an
 * operating-system error, even if it happens while inspecting metadata. */
static int read_exact(fd, buf, size)
int fd, size;
byte *buf;
{
    int n = read(fd, buf, size);
    if (n < 0)
        return DBF_IO;
    return n == size ? DBF_OK : DBF_FORMAT;
}

int dbf_open(out, path, writable)
dbf_t **out;
const char *path;
int writable;
{
    byte h[32];
    dbf_field_t f;
    dbf_t *db;
    int fd, n, len, width, i, rc;
    long count;
    *out = 0;
    fd = open(path, writable ? O_RDWR : O_RDONLY);
    if (fd < 0)
        return DBF_IO;
    rc = read_exact(fd, h, 32);
    if (rc)
        goto bad_header;
    rc = DBF_FORMAT;
    /* Version 03 can also carry transaction, encryption or production-index flags. */
    if (h[0] != 3 || h[14] == 1 || h[15] == 1 || h[28]) {
        rc = DBF_TYPE;
        goto bad_header;
    }
    len = word(h + 8);
    width = word(h + 10);
    if (len < 65 || (len - 33) % 32 || width < 2 || width > MAX_RECORD || h[7] >= 128)
        goto bad_header;
    n = (len - 33) / 32;
    if (n > MAX_FIELDS) {
        rc = DBF_RANGE;
        goto bad_header;
    }
    count = ((long)h[7] << 24) | ((long)h[6] << 16) | ((long)h[5] << 8) | h[4];
    if (count > (LAST_POS - len - 1) / width)
        goto bad_header;
    db = allocdb(n);
    if (!db) {
        rc = DBF_MEMORY;
        goto bad_header;
    }
    db->fd = fd;
    db->count = count;
    db->writable = writable;
    for (i = 0; i < n; ++i) {
        rc = read_exact(fd, h, 32);
        if (rc)
            goto bad;
        memcpy(f.name, h, sizeof(f.name));
        f.type = h[11];
        f.width = h[16];
        f.decimals = h[17];
        rc = column(db, i, &f);
        if (rc)
            goto bad;
    }
    rc = read_exact(fd, h, 1);
    if (rc)
        goto bad;
    if (db->width != width || *h != 13) {
        rc = DBF_FORMAT;
        goto bad;
    }
    if (count) {
        if (!position(db, len + count * width - 1)) {
            rc = DBF_IO;
            goto bad;
        }
        rc = read_exact(fd, h, 1);
        if (rc)
            goto bad;
    }
    db->row = (char *)malloc(width);
    if (!db->row) {
        rc = DBF_MEMORY;
        goto bad;
    }
    *out = db;
    return DBF_OK;
bad:
    dbf_close(db);
    return rc;
bad_header:
    close(fd);
    return rc;
}

int dbf_create(out, path, fields, n)
dbf_t **out;
const char *path;
const dbf_field_t *fields;
int n;
{
    byte h[32];
    dbf_t *db;
    int i, rc;
    *out = 0;
    if (n < 1 || n > MAX_FIELDS)
        return DBF_RANGE;
    db = allocdb(n);
    if (!db)
        return DBF_MEMORY;
    for (i = 0; i < n; ++i) {
        rc = column(db, i, fields + i);
        if (rc)
            goto bad;
    }
    db->row = (char *)malloc(db->width);
    if (!db->row) {
        rc = DBF_MEMORY;
        goto bad;
    }
    rc = DBF_IO;
    db->fd = open(path, O_RDWR | O_CREAT | O_EXCL, 0666);
    if (db->fd < 0)
        goto bad;
    memset(h, 0, 32);
    h[0] = 3;
    encode(h + 8, 2, (long)db->header);
    encode(h + 10, 2, (long)db->width);
    if (write(db->fd, h, 32) != 32)
        goto bad;
    for (i = 0; i < n; ++i) {
        memset(h, 0, 32);
        memcpy(h, fields[i].name, strlen(fields[i].name));
        h[11] = fields[i].type;
        h[16] = fields[i].width;
        h[17] = fields[i].decimals;
        if (write(db->fd, h, 32) != 32)
            goto bad;
    }
    h[0] = 13;
    h[1] = 26;
    if (write(db->fd, h, 2) != 2)
        goto bad;
    db->writable = 1;
    dbf_blank(db);
    *out = db;
    return DBF_OK;
bad:
    i = db->fd;
    dbf_close(db);
    if (i >= 0)
        unlink(path);
    return rc;
}

long dbf_count(db)
const dbf_t *db;
{
    return db->count;
}

int dbf_fields(db)
const dbf_t *db;
{
    return db->nfield;
}

const dbf_field_t *dbf_field(db, i)
const dbf_t *db;
int i;
{
    return i >= 0 && i < db->nfield ? &db->col[i].spec : 0;
}

void dbf_blank(db)
dbf_t *db;
{
    memset(db->row, ' ', db->width);
    db->loaded = 1;
}

int dbf_load(db, n)
dbf_t *db;
long n;
{
    db->loaded = 0;
    if (n < 0 || n >= db->count)
        return DBF_RANGE;
    if (!position(db, db->header + n * db->width) ||
        read(db->fd, db->row, db->width) != db->width)
        return DBF_IO;
    if (db->row[0] != ' ' && db->row[0] != '*')
        return DBF_FORMAT;
    db->loaded = 1;
    return DBF_OK;
}

int dbf_save(db, n)
dbf_t *db;
long n;
{
    byte buf[4];
    if (!db->writable)
        return DBF_RDONLY;
    if (!db->loaded || n < 0 || n > db->count)
        return DBF_RANGE;
    if (n == db->count && n >= (LAST_POS - db->header - 1) / db->width)
        return DBF_RANGE;
    if (!position(db, db->header + n * db->width) ||
        write(db->fd, db->row, db->width) != db->width)
        return DBF_IO;
    /* Publish the count last so a failed append may be retried at n. */
    if (n == db->count) {
        buf[0] = 26;
        if (write(db->fd, buf, 1) != 1 || !position(db, 4L))
            return DBF_IO;
        encode(buf, 4, n + 1);
        if (write(db->fd, buf, 4) != 4)
            return DBF_IO;
        ++db->count;
    }
    return DBF_OK;
}

int dbf_deleted(db)
const dbf_t *db;
{
    return db->loaded ? db->row[0] == '*' : DBF_RANGE;
}

int dbf_delete(db, deleted)
dbf_t *db;
int deleted;
{
    if (!db->writable)
        return DBF_RDONLY;
    if (!db->loaded)
        return DBF_RANGE;
    db->row[0] = deleted ? '*' : ' ';
    return DBF_OK;
}

int dbf_get(db, i, out, size)
const dbf_t *db;
int i, size;
char *out;
{
    const dbf_field_t *f = dbf_field(db, i);
    if (!db->loaded || !f || size <= f->width)
        return DBF_RANGE;
    memcpy(out, db->row + db->col[i].offset, f->width);
    out[f->width] = 0;
    return DBF_OK;
}

int dbf_put(db, i, text)
dbf_t *db;
int i;
const char *text;
{
    const dbf_field_t *f = dbf_field(db, i);
    char *p;
    int n = 0;
    if (!db->writable)
        return DBF_RDONLY;
    if (!db->loaded || !f)
        return DBF_RANGE;
    while (text[n])
        if (++n > f->width)
            return DBF_RANGE;
    p = db->row + db->col[i].offset;
    memset(p, ' ', f->width);
    if (f->type == 'N')
        p += f->width - n;
    memcpy(p, text, n);
    return DBF_OK;
}
