/* CP/M backend. Save and restore the user and drive around BDOS calls;
 * the browser keeps its own location independently of the command processor. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cpm.h>
#include <x86.h>
#include <util.h>
#include <dirent.h>
#include "fsave.h"
#include "attrs.h"
#include "sweep.h"

/* Concurrent kernels can return physical disk errors to this process.
 * Classic BDOS lacks function 45, so preflight read-only operations too. */
void disk_init(void)
{
    if (osver() >= 0x30)
        bdos(45, 255);
}

Area disk_current(void)
{
    Area a;
    a.drive = getcurdrv();
    a.user = bdos(32, 255);
    return a;
}

void disk_path(char *path, Area area, const char *name)
{
    sprintf(path, "%d/%c:%s", area.user, 'A' + area.drive, name);
}

int disk_same_area(Area a, Area b)
{
    return a.drive == b.drive && (a.user == b.user || (osver() >= 0x31 && dirent_is_fat(a.drive)));
}

static int by_name(const void *a, const void *b)
{
    return strcmp(((const Entry *)a)->name, ((const Entry *)b)->name);
}

int disk_scan(Area area, const char *pattern, Entry **entries, int *count)
{
    char path[PATH_LEN], name[NAME_LEN];
    dirent_t *root, *d;
    Entry *list = NULL;
    int n = 0, rc;

    name_search_mask(pattern, name);
    disk_path(path, area, name);
    rc = dirent_load(path, &root, NULL, NULL, 0, DIRENT_ALL_EXTENTS);
    if (rc && rc != 255)
        return 0;
    for (d = root; d; d = d->next)
        ++n;
    if (n) {
        list = calloc(n, sizeof(*list));
        if (!list) {
            dirent_free(root);
            return 0;
        }
    }
    n = 0;
    for (d = root; d; d = d->next) {
        if (d->is_dir || d->entry[0] > 15)
            continue;
        if (!name_decode(d->entry, name) || !name_matches(name, pattern))
            continue;
        strcpy(list[n].name, name);
        list[n].hidden = dirent_is_hidden(d);
        list[n].system = !!dirent_is_sys(d);
        list[n].readonly = !!dirent_is_ro(d);
        list[n].allocated = d->blocks * (d->block_size / 1024);
        ++n;
    }
    dirent_free(root);
    if (n > 1)
        qsort(list, n, sizeof(*list), by_name);
    *entries = list;
    *count = n;
    return 1;
}

long disk_length(const char *path)
{
    long length;
    unsigned char fcb[36];
    int olduser, user;
    if (!fs_length(path, &length))
        return -1;
    if (length >= 0)
        return length;
    memset(fcb, 0, sizeof(fcb));
    user = fcbinit((char *)path, fcb);
    if (user < 0)
        return -1;
    olduser = bdos(32, 255);
    bdos(32, user);
    /* CP/M-86 1.1 returns the record count in the FCB, even when AL
     * is FF. Search first so a missing file is distinct from an empty one.
     * Function 17 writes a directory record to the default DMA buffer. */
    bdos(26, 0x80);
    length = -1;
    if (bdos(17, (int)fcb) != 255) {
        bdos(35, (int)fcb);
        length = (fcb[33] + 256L * fcb[34] + 65536L * fcb[35]) * 128L;
    }
    bdos(32, olduser);
    return length;
}

long disk_free_k(Area area)
{
    unsigned char dma[128];
    int seg, off, olddrive, mask = 0, byte = 0;
    unsigned long block, available = 0;
    dpb_t dpb;
    if (osver() >= 0x30) {
        int rc;
        memset(dma, 0, sizeof(dma));
        /* BDOS 46 writes three little-endian bytes to the process DMA.
         * Restore the default DMA before the next Aztec runtime call. */
        bdos(26, (int)dma);
        rc = bdos(46, area.drive);
        bdos(26, 0x80);
        if (rc == 255)
            return -1;
        return (dma[0] + 256L * dma[1] + 65536L * dma[2]) / 8;
    }
    /* Classic BDOS exposes the allocation bitmap of the selected drive,
     * most significant bit first. DSM is the last block, not the count. */
    olddrive = getcurdrv();
    setcurdrv(area.drive);
    dpb_load(area.drive, &dpb);
    bdosx(27, 0, &seg, &off);
    if ((seg || off) && dpb.bsh >= 3 && dpb.bsh <= 8) {
        for (block = 0; block <= dpb.dsm; ++block) {
            if (!mask) {
                byte = peekb(off++, seg);
                mask = 128;
            }
            if (!(byte & mask))
                ++available;
            mask >>= 1;
        }
        available <<= dpb.bsh - 3;
    } else
        available = (unsigned long)-1;
    setcurdrv(olddrive);
    return (long)available;
}

/* Classic BDOS takes the new directory name literally and can clear its
 * attribute bits. Verify the live flags after the name has moved. */
int disk_rename(Area area, const char *from, const char *to)
{
    unsigned char fcb[52];
    char path[PATH_LEN];
    int old = bdos(32, 255), ok, flags;
    memset(fcb, 0, sizeof(fcb));
    disk_path(path, area, from);
    flags = attrs_read(path);
    if (flags < 0 || (flags & ATTR_RO))
        return 0;
    fcbinit(path, fcb);
    disk_path(path, area, to);
    fcbinit(path, fcb + 16);
    bdos(32, area.user);
    bdos(26, 0x80);
    ok = bdos(17, (int)(fcb + 16)) == 255 && bdos(23, (int)fcb) != 255;
    bdos(32, old);
    if (!ok)
        return RENAME_FAILED;
    return attrs_write(path, flags) ? RENAME_OK : RENAME_ATTRS;
}

int disk_delete(Area area, const char *name)
{
    unsigned char fcb[36];
    char path[PATH_LEN];
    int old = bdos(32, 255), ok, flags;
    memset(fcb, 0, sizeof(fcb));
    disk_path(path, area, name);
    flags = attrs_read(path);
    if (flags < 0 || (flags & ATTR_RO))
        return 0;
    fcbinit(path, fcb);
    bdos(32, area.user);
    ok = bdos(19, (int)fcb) != 255;
    bdos(32, old);
    return ok;
}
