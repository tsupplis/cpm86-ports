/* CP/M test client. The host checks both the exact byte count and file bytes.
 * An explicit input length keeps CP/M record padding out of the stream. */
#include <stdio.h>
#include <stdlib.h>
#include "uzlib.h"

typedef struct {
    FILE *input, *output;
    long remaining, written;
    int fail_write;
} files;

static int read_byte(void *context)
{
    files *f = context;
    if (!f->remaining)
        return -1;
    --f->remaining;
    return getc(f->input);
}

static int write_chunk(void *context, const unsigned char *data, unsigned size)
{
    files *f = context;
    if (f->fail_write || fwrite(data, 1, size, f->output) != size)
        return -1;
    f->written += size;
    return 0;
}

int main(int argc, char **argv)
{
    files f;
    unsigned capacity;
    unsigned char *window;
    int result;

    if (argc != 4)
        return 1;
    f.remaining = atol(argv[1]);
    capacity = (unsigned)atol(argv[2]);
    f.fail_write = atoi(argv[3]);
    f.written = 0;
    f.input = fopen("PACK.DAT", "r");
    f.output = fopen("OUT.DAT", "w");
    window = malloc(capacity ? capacity : 1);
    if (!f.input || !f.output || !window)
        return 1;
    result = uz_inflate(read_byte, write_chunk, &f, window, capacity);
    if (fclose(f.input) || fclose(f.output))
        return 1;
    free(window);
    printf("UZ %d %ld %ld\n", result, f.written, f.remaining);
    return 0;
}
