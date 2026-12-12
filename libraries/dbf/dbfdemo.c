#include <stdio.h>
#include "dbf.h"

/* Inspect a table without changing it. */
int main(argc, argv)
int argc;
char **argv;
{
    dbf_t *db;
    const dbf_field_t *f;
    int i, rc;
    if (argc != 2) {
        puts("Usage: DBFDEMO table.dbf");
        return 1;
    }
    rc = dbf_open(&db, argv[1], 0);
    if (rc) {
        printf("Open error %d\n", rc);
        return 1;
    }
    printf("%ld records\n", dbf_count(db));
    for (i = 0; i < dbf_fields(db); ++i) {
        f = dbf_field(db, i);
        printf("%s %c %d %d\n", f->name, f->type, (int)f->width, (int)f->decimals);
    }
    return dbf_close(db) != 0;
}
