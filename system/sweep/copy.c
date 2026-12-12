#include <stdio.h>
#include "attrs.h"
#include <string.h>
#include "sweep.h"
#include "fsave.h"

/* Use a length-bounded binary stream. Ctrl-Z and trailing zero bytes are
 * data. Classic kernels expose whole records, later ones a final byte count. */
static int transfer(FILE *src, FILE *dst, long bytes, file_stamp *stamp)
{
    char block[1024];
    unsigned n;
    while (bytes > 0) {
        n = bytes < (long)sizeof(block) ? (unsigned)bytes : sizeof(block);
        if (fread(block, 1, n, src) != n || fwrite(block, 1, n, dst) != n)
            return 0;
        fs_count(stamp, block, n);
        bytes -= n;
    }
    return !ferror(src) && !ferror(dst);
}

int copy_file(const char *source, const char *target, int (*confirm)(const char *),
              CopyReport *report)
{
    file_stamp expected, actual, written;
    int flags, previous, ok, status;
    FILE *src, *dst;

    memset(report, 0, sizeof(*report));
    flags = attrs_read(source);
    if (flags < 0)
        return COPY_SOURCE;
    previous = attrs_read(target);
    if (previous == ATTR_ERROR)
        return COPY_INSPECT;
    if (previous >= 0 && (previous & ATTR_RO))
        return COPY_PROTECTED;
    if (!attrs_supported(target, flags))
        return COPY_UNSUPPORTED;

    /* Only confirm a writable destination whose contents we can identify.
     * fs_commit rechecks its protection and compares the file moved aside. */
    if (previous != ATTR_ABSENT) {
        if (!fs_stamp(target, &expected))
            return COPY_INSPECT;
        if (!confirm(target))
            return COPY_DECLINED;
    }
    report->size = disk_length(source);
    if (report->size < 0 || !(src = fopen(source, "r")))
        return COPY_SOURCE;
    dst = fs_create(report->temporary, sizeof(report->temporary), target);
    if (!dst) {
        fclose(src);
        return COPY_CREATE;
    }
    written.size = 0;
    written.crc = ~0UL;
    ok = transfer(src, dst, report->size, &written);
    if (fclose(src))
        ok = 0;
    if (fclose(dst))
        ok = 0;
    status = COPY_VERIFY;
    if (ok && fs_setlength(report->temporary, report->size) &&
        fs_stamp(report->temporary, &actual) && actual.size == written.size &&
        actual.crc == written.crc) {
        /* Another process can change the source after the first open. Check
         * its current content, length and attributes before installing. */
        if (fs_stamp(source, &actual) && actual.size == written.size && actual.crc == written.crc &&
            disk_length(source) == written.size && attrs_read(source) == flags)
            return fs_commit(target, &expected, previous, flags, &written, report);
        status = COPY_CHANGED;
    }
    if (remove(report->temporary) == 0)
        report->temporary[0] = 0;
    return status;
}
