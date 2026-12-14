/* Estimate what the next command can use after CONFVIEW exits. Keep
 * addresses in 16-byte paragraphs until the final conversion to KiB. */
#include <stdio.h>
#include <cpm.h>
#include <x86.h>
#include "util.h"
#include "config.h"

#define MAX_REGIONS 128
#define RAM_END     0xa000U

typedef struct {
    unsigned start, end;
} region_t;

typedef struct {
    region_t region[MAX_REGIONS];
    unsigned count, limit;
} memory_map_t;

/* A free list can split a contiguous run across several descriptors.
 * Insert by address so the loader allocation can bridge two free runs.
 * Reject overlapping or cyclic entries and 16-bit address wrap. */
static int add_region(memory_map_t *map, int segment, unsigned offset)
{
    unsigned start = peekw(offset, segment);
    unsigned size = peekw(offset + 2, segment);
    unsigned i = map->count;
    region_t *r = map->region;

    if (!size || start >= RAM_END || size > RAM_END - start ||
        i == MAX_REGIONS) return 0;
    while (i && r[i - 1].start > start) {
        r[i] = r[i - 1];
        --i;
    }
    if ((i && r[i - 1].end > start) ||
        (i < map->count && start + size > r[i + 1].start)) return 0;
    r[i].start = start;
    r[i].end = start + size;
    ++map->count;
    return 1;
}

/* P_PDADR supplies both the SYSDAT segment and our process descriptor.
 * GET MAX MEM would reserve memory and deduct our own usage from MMP.
 * Instead count the private loader's full memory allocation unit (MAU),
 * including alignment space, and the system free list (MFL). */
static int concurrent_map(memory_map_t *map)
{
    int segment, offset;
    unsigned pd, ms, mau, md, start, size;

    bdosx(156, 0, &segment, &offset);
    pd = offset;
    if (!segment || !pd || pd > 0xffe8) return 0;
    map->limit = peekw(0x4c, segment);
    if (!map->limit) return 0;

    /* This CMD has one private load segment. Never count shared memory
     * or guess ownership if the loader uses a different layout. */
    ms = peekw(pd + 0x16, segment);
    if (!ms || ms > 0xfff6 || peekw(ms, segment) ||
        (peekw(ms + 6, segment) & 3) != 1) return 0;
    mau = peekw(ms + 8, segment);
    if (!mau || mau > 0xfffa || !add_region(map, segment, mau + 2)) return 0;

    start = peekw(ms + 2, segment);
    size = peekw(ms + 4, segment);
    if (!size || start < map->region[0].start || start >= map->region[0].end ||
        size > map->region[0].end - start) return 0;

    md = peekw(0x5a, segment);
    while (md) {
        if (md > 0xfffa || !add_region(map, segment, md + 2)) return 0;
        md = peekw(md, segment);
    }
    return 1;
}

/* PC CP/M-86 1.1 keeps a table of free regions and a stack of used
 * MCBs. Warm boot releases the current MCB only. Require the known
 * system data address and check the stack pointer against its count. */
static int single_map(memory_map_t *map)
{
    int segment, offset;
    unsigned count, used, current, i;

    bdosx(49, 0, &segment, &offset);
    if (!segment || offset != 0x24a0) return 0;
    count = peekb(0x232a, segment);
    used = peekb(0x2393, segment);
    current = peekw(0x2394, segment);
    if (count > 16 || !used || used > 8 ||
        current != 0x2393 - 5 * used) return 0;
    if (!add_region(map, segment, current)) return 0;
    for (i = 0; i < count; ++i)
        if (!add_region(map, segment, 0x232b + 4 * i)) return 0;
    return 1;
}

void read_memory(system_config_t *info, int type, int version)
{
    memory_map_t map;
    unsigned i, run = 0, total = 0, largest = 0;
    region_t *r = map.region;
    unsigned block[3];

    map.count = map.limit = 0;
    if (type == 0x14) {
        if (version != 0x31 && version != 0x32 &&
            version != 0x41 && version != 0x62) return;
        if (!concurrent_map(&map)) return;
    } else if (type != 0x10) return;
    else if (version != 0x22 || !single_map(&map)) {
        /* Other single-user kernels expose only the current largest
         * block. Function 53 is a read-only query on these systems. */
        block[0] = block[2] = 0;
        block[1] = 0xfffe;
        if (!bdos(53, (int)block) && block[1] < 0xfffe)
            sprintf(info->largest_now, "%uK", block[1] / 64);
        return;
    }

    for (i = 0; i < map.count; ++i) {
        if (i && r[i - 1].end != r[i].start) run = 0;
        run += r[i].end - r[i].start;
        total += r[i].end - r[i].start;
        if (run > largest) largest = run;
    }
    if (map.limit) {
        sprintf(info->limit, "%uK", map.limit / 64);
        if (largest > map.limit) largest = map.limit;
    }
    sprintf(info->free_ram, "%uK", total / 64);
    sprintf(info->usable, "%uK", largest / 64);
}
