#include <stdio.h>
#include <string.h>
#include "dbf.h"

static dbf_field_t fields[] = {{"NAME", 'C', 100, 0},
                               {"AMOUNT", 'N', 14, 4},
                               {"DAY", 'D', 8, 0},
                               {"ACTIVE", 'L', 1, 0}};

#define CHECK(x)                                                                     \
    do {                                                                             \
        if (!(x)) {                                                                  \
            printf("DBF failure %d\n", __LINE__);                                    \
            return 1;                                                                \
        }                                                                            \
    } while (0)

/* The host supplies three one-record tables with physical CP/M padding. */
static int padding_cases()
{
    static char name[] = "pad0.dbf";
    char value[64];
    dbf_t *db;
    int i;
    for (i = 0; i < 3; ++i) {
        name[3] = '0' + i;
        CHECK(dbf_open(&db, name, 1) == DBF_OK);
        CHECK(dbf_count(db) == 1 && dbf_load(db, 1L) == DBF_RANGE);
        CHECK(dbf_load(db, 0L) == DBF_OK && dbf_get(db, 0, value, sizeof(value)) == DBF_OK);
        CHECK(memcmp(value, "A\032B", 3) == 0);
        dbf_blank(db);
        CHECK(dbf_put(db, 0, "NEXT") == DBF_OK && dbf_save(db, 1L) == DBF_OK);
        CHECK(dbf_close(db) == DBF_OK);
    }
    return 0;
}

int main()
{
    dbf_t *db, *other;
    char buf[101];
    CHECK(dbf_open(&db, "input.dbf", 1) == 0);
    CHECK(dbf_count(db) == 600 && dbf_fields(db) == 4);
    CHECK(dbf_field(db, 1)->decimals == 4 && dbf_field(db, 2)->type == 'D');
    CHECK(dbf_load(db, 600L) == DBF_RANGE);
    CHECK(dbf_load(db, 550L) == 0 && dbf_get(db, 0, buf, 101) == 0);
    CHECK(strncmp(buf, "ROW550 ", 7) == 0);
    CHECK(dbf_put(db, 1, "-12345678.9012") == 0);
    CHECK(dbf_delete(db, 1) == 0 && dbf_save(db, 550L) == 0);
    CHECK(dbf_load(db, 550L) == 0 && dbf_deleted(db) == 1);
    CHECK(dbf_delete(db, 0) == 0 && dbf_save(db, 550L) == 0);
    dbf_blank(db);
    CHECK(dbf_put(db, 0, "APPENDED") == 0 && dbf_put(db, 3, "F") == 0);
    CHECK(dbf_delete(db, 1) == 0 && dbf_save(db, 600L) == 0);
    CHECK(dbf_close(db) == 0);
    CHECK(dbf_open(&db, "input.dbf", 0) == 0 && dbf_count(db) == 601);
    CHECK(dbf_load(db, 600L) == 0 && dbf_deleted(db) == 1);
    CHECK(dbf_save(db, 600L) == DBF_RDONLY && dbf_close(db) == 0);
    /* Only the first NUL matters; callers need not clear unused name bytes. */
    fields[0].name[10] = 'X';
    CHECK(dbf_create(&db, "new.dbf", fields, 4) == 0);
    CHECK(dbf_put(db, 0, "NEW") == 0 && dbf_put(db, 2, "20261212") == 0);
    CHECK(dbf_save(db, 0L) == 0 && dbf_close(db) == 0);
    CHECK(dbf_create(&other, "new.dbf", fields, 4) != 0);
    CHECK(padding_cases() == 0);
    puts("DBF tests passed");
    return 0;
}
