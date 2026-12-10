#ifndef COPY_H
#define COPY_H
#include "names.h"

/* An unsuccessful installation may leave the verified new file and the
 * previous destination on disk. A populated path always names a survivor. */
typedef struct {
    long size;
    char temporary[PATH_LEN], backup[PATH_LEN];
} CopyReport;

enum CopyStatus {
    COPY_OK,
    COPY_DECLINED,
    COPY_PROTECTED,
    COPY_INSPECT,
    COPY_SOURCE,
    COPY_CREATE,
    COPY_VERIFY,
    COPY_CHANGED,
    COPY_INSTALL,
    COPY_FLAGS,
    COPY_UNSUPPORTED
};

int copy_file(const char *source, const char *target, int (*confirm)(const char *target),
              CopyReport *report);
#endif
