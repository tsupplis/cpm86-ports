/* Empty, damaged and very large databases. The argument selects the case;
 * test-integrity.py prepares the files. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include "ndbm.h"

#define BIG 600

static char value[BIG];

static void need(ok, message)
int ok;
char *message;
{
    if (!ok) { printf("FAIL: %s\n", message); exit(1); }
}

static datum make(text, size)
char *text;
int size;
{
    datum d;
    d.dptr = text; d.dsize = size;
    return d;
}

static DBM *opened()
{
    DBM *db = dbm_open("EDGE", O_RDWR, 0);
    need(db != NULL, "open");
    return db;
}

/* Listing nothing leaves a database that accepts its first record. */
static void empty()
{
    DBM *db = opened();
    datum got;

    got = dbm_firstkey(db);
    need(got.dptr == NULL && !dbm_error(db), "empty listing");
    need(dbm_store(db, make("k", 2), make("v", 2), DBM_INSERT) == 0, "first store");
    got = dbm_fetch(db, make("k", 2));
    need(got.dptr != NULL && *got.dptr == 'v', "first fetch");
    dbm_close(db);
}

/* One large record fills a page, so splits reach far into the file. Every
 * store that reports success must still be there after reopening. */
static void large()
{
    DBM *db = opened();
    datum got;
    char name[8];
    int i, stored, listed = 0;

    for (stored = 0; stored < 40; stored++) {
        sprintf(name, "key%d", stored);
        memset(value, stored + 1, BIG);
        if (dbm_store(db, make(name, strlen(name) + 1), make(value, BIG), DBM_INSERT) != 0)
            break;
    }
    need(stored > 5, "large stores");
    dbm_close(db);
    db = opened();
    for (i = 0; i < stored; i++) {
        sprintf(name, "key%d", i);
        got = dbm_fetch(db, make(name, strlen(name) + 1));
        need(got.dptr != NULL && got.dsize == BIG && got.dptr[9] == i + 1,
             "stored record persisted");
    }
    dbm_close(db);
    printf("stored %d\n", stored);
}

/* A damaged page is an error, and nothing outside the handle changes. */
static void damaged()
{
    DBM *db;
    datum got;
    char *after;
    int i, n = 0;

    db = opened();
    after = malloc(2048);
    need(after != NULL, "memory");
    memset(after, 90, 2048);
    for (got = dbm_firstkey(db); got.dptr != NULL && n < 600; got = dbm_nextkey(db))
        n++;
    need(n < 600, "listing ends");
    need(dbm_error(db) != 0, "listing reports the damage");
    dbm_clearerr(db);
    need(dbm_store(db, make("x", 2), make("12345678", 9), DBM_REPLACE) < 0, "store refused");
    for (i = 0; i < 2048; i++)
        need(after[i] == 90, "memory intact");
    dbm_close(db);
}

int main(argc, argv)
int argc;
char **argv;
{
    switch (argc > 1 ? argv[1][0] : 0) {
    case '0': empty(); break;
    case '1': large(); break;
    case '2': damaged(); break;
    default: need(0, "case number");
    }
    puts("EDGE PASS");
    return 0;
}
