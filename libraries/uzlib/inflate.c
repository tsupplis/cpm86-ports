/*
 * uzlib  -  tiny deflate/inflate library (deflate, gzip, zlib)
 *
 * Copyright (c) 2003 by Joergen Ibsen / Jibz
 * All Rights Reserved
 * http://www.ibsensoftware.com/
 *
 * Copyright (c) 2014-2018 by Paul Sokolovsky
 *
 * This software is provided 'as-is', without any express
 * or implied warranty.  In no event will the authors be
 * held liable for any damages arising from the use of
 * this software.
 *
 * Permission is granted to anyone to use this software
 * for any purpose, including commercial applications,
 * and to alter it and redistribute it freely, subject to
 * the following restrictions:
 *
 * 1. The origin of this software must not be
 *    misrepresented; you must not claim that you
 *    wrote the original software. If you use this
 *    software in a product, an acknowledgment in
 *    the product documentation would be appreciated
 *    but is not required.
 *
 * 2. Altered source versions must be plainly marked
 *    as such, and must not be misrepresented as
 *    being the original software.
 *
 * 3. This notice may not be removed or altered from
 *    any source distribution.
 */

/* Altered for Aztec C86: raw streams, caller-owned circular history and
 * synchronous I/O. There is no global decoder state or heap allocation. */
#include "uzlib.h"
#include <string.h>

typedef struct {
    uz_reader read_byte;
    uz_writer write_chunk;
    void *context;
    unsigned char *window;
    unsigned capacity, next, filled;
    unsigned tag, bits;
    int eof;
} stream;

/* Counts by code length and symbols in canonical order. The distance
 * alphabet needs only 32 slots, versus 288 for literals and lengths. */
typedef struct {
    unsigned count[16];
    unsigned depth;  /* Zero for an empty distance alphabet. */
    unsigned *symbols;
} tree;

static int next_byte(stream *s)
{
    int c = s->eof ? -1 : s->read_byte(s->context);
    if (c < 0) {
        s->eof = 1;
        return 0;
    }
    return c;
}

/* Consume exactly the requested bits; never fetch past a final block. */
static unsigned read_bits(stream *s, unsigned n)
{
    unsigned value = 0, mask = 1;
    while (n--) {
        if (!s->bits) {
            s->tag = next_byte(s);
            s->bits = 8;
        }
        if (s->tag & 1)
            value |= mask;
        s->tag >>= 1;
        --s->bits;
        mask <<= 1;
    }
    return value;
}

static int emit(stream *s, unsigned char c)
{
    s->window[s->next++] = c;
    if (s->filled < s->capacity)
        ++s->filled;
    if (s->next == s->capacity) {
        s->next = 0;
        if (s->write_chunk(s->context, s->window, s->capacity))
            return UZ_OUTPUT;
    }
    return UZ_OK;
}

/* Sort symbols by length, rejecting over-subscribed and incomplete trees.
 * DEFLATE permits one single-bit code in the data alphabets, and an empty
 * distance alphabet in a literal-only block. */
static int build(tree *t, const unsigned char *lengths, unsigned n,
                 int allow_single, int allow_empty)
{
    unsigned offsets[16], i, slots = 1, total = 0;
    t->depth = 0;
    memset(t->count, 0, sizeof(t->count));
    for (i = 0; i < n; ++i)
        ++t->count[lengths[i]];
    for (i = 1; i <= 15; ++i) {
        slots <<= 1;
        if (t->count[i] > slots)
            return UZ_DATA;
        if (t->count[i])
            t->depth = i;
        slots -= t->count[i];
        offsets[i] = total;
        total += t->count[i];
    }
    if (slots && !(allow_single && total == 1 && t->count[1]) &&
        !(allow_empty && !total))
        return UZ_DATA;
    for (i = 0; i < n; ++i)
        if (lengths[i])
            t->symbols[offsets[lengths[i]]++] = i;
    return UZ_OK;
}

/* At each depth, skip all shorter codes. Unsigned arithmetic keeps
 * the longest (15-bit) codes representable on the 8086. This takes its
 * bits itself: calling read_bits for each made decoding 58% slower. */
static int symbol(stream *s, const tree *t)
{
    register const unsigned *count = t->count + 1;
    register unsigned code = 0;
    unsigned skipped = 0, tag = s->tag, bits = s->bits, depth = t->depth;
    int found = UZ_DATA;

    while (depth--) {
        if (!bits) {
            tag = next_byte(s);
            bits = 8;
        }
        code = (code << 1) | (tag & 1);
        tag >>= 1;
        --bits;
        if (code < *count) {
            found = t->symbols[skipped + code];
            break;
        }
        code -= *count;
        skipped += *count++;
    }
    s->tag = tag;
    s->bits = bits;
    return found;
}

static int block_trees(stream *s, tree *lit, tree *dist, int fixed)
{
    static const unsigned char order[] = {
        16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
    };
    unsigned char lengths[288 + 32];
    unsigned nl, nd, nc, i, run, value;
    int code;

    if (fixed) {
        nl = 288;
        nd = 32;
        memset(lengths, 8, 144);
        memset(lengths + 144, 9, 112);
        memset(lengths + 256, 7, 24);
        memset(lengths + 280, 8, 8);
        memset(lengths + nl, 5, nd);
    } else {
        nl = 257 + read_bits(s, 5);
        nd = 1 + read_bits(s, 5);
        nc = 4 + read_bits(s, 4);
        if (nl > 286)
            return UZ_DATA;
        memset(lengths, 0, 19);
        for (i = 0; i < nc; ++i)
            lengths[order[i]] = read_bits(s, 3);
        /* Borrow the literal tree until both alphabets have been read. */
        if (build(lit, lengths, 19, 0, 0))
            return UZ_DATA;
        for (i = 0; i < nl + nd;) {
            code = symbol(s, lit);
            if (code < 0 || s->eof)
                return UZ_DATA;
            if (code < 16) {
                lengths[i++] = code;
                continue;
            }
            value = 0;
            if (code == 16) {
                if (!i)
                    return UZ_DATA;
                value = lengths[i - 1];
                run = 3 + read_bits(s, 2);
            } else if (code == 17) {
                run = 3 + read_bits(s, 3);
            } else {
                run = 11 + read_bits(s, 7);
            }
            if (run > nl + nd - i)
                return UZ_DATA;
            memset(lengths + i, value, run);
            i += run;
        }
        if (!lengths[256])
            return UZ_DATA;
    }
    if (build(lit, lengths, nl, 1, 0))
        return UZ_DATA;
    return build(dist, lengths + nl, nd, 1, 1);
}

static int coded_block(stream *s, int fixed)
{
    tree lit, dist;
    unsigned literals[288], distances[32];
    unsigned length, offset, extra, source;
    int code, result;

    lit.symbols = literals;
    dist.symbols = distances;
    result = block_trees(s, &lit, &dist, fixed);
    while (!result && !s->eof) {
        code = symbol(s, &lit);
        if (code < 0 || s->eof)
            return UZ_DATA;
        if (code < 256) {
            result = emit(s, (unsigned char)code);
            continue;
        }
        if (code == 256)
            break;
        if (code > 285)
            return UZ_DATA;
        /* Lengths 3..10 and 258 have no extra bits. Between them the
         * base doubles every four codes. Distances double every two. */
        code -= 257;
        if (code < 8)
            length = 3 + code;
        else if (code == 28)
            length = 258;
        else {
            extra = (code >> 2) - 1;
            length = 3 + ((4U + (code & 3)) << extra) + read_bits(s, extra);
        }
        code = symbol(s, &dist);
        if (code < 0 || code > 29)
            return UZ_DATA;
        if (code < 4)
            offset = 1 + code;
        else {
            extra = (code >> 1) - 1;
            offset = 1 + ((2U + (code & 1)) << extra) + read_bits(s, extra);
        }
        if (s->eof)
            return UZ_INPUT;
        if (offset > s->capacity)
            return UZ_WINDOW;
        if (offset > s->filled)
            return UZ_DATA;
        /* Copy forward one byte at a time: an overlapping match can read
         * bytes produced by this same match, even across a window flush. */
        source = s->next >= offset ? s->next - offset : s->capacity - (offset - s->next);
        while (length-- && !result) {
            result = emit(s, s->window[source]);
            if (++source == s->capacity)
                source = 0;
        }
    }
    return result;
}

static int stored_block(stream *s)
{
    unsigned length, complement;
    int c, result;
    s->bits = 0;  /* Stored blocks start at the next byte boundary. */
    length = read_bits(s, 16);
    complement = read_bits(s, 16);
    if ((length ^ complement) != 0xffffU)
        return UZ_DATA;
    /* Count down directly: 65535 is a valid length on a 16-bit target. */
    while (length--) {
        c = next_byte(s);
        if (s->eof)
            return UZ_INPUT;
        result = emit(s, (unsigned char)c);
        if (result)
            return result;
    }
    return UZ_OK;
}

int uz_inflate(uz_reader read_byte, uz_writer write_chunk, void *context,
               unsigned char *window, unsigned capacity)
{
    stream s;
    unsigned final, type;
    int result;

    if (!read_byte || !write_chunk || !window || !capacity || capacity > 32768U)
        return UZ_ARG;
    s.read_byte = read_byte;
    s.write_chunk = write_chunk;
    s.context = context;
    s.window = window;
    s.capacity = capacity;
    s.next = s.filled = s.bits = s.eof = 0;
    do {
        final = read_bits(&s, 1);
        type = read_bits(&s, 2);
        if (type == 0)
            result = stored_block(&s);
        else if (type < 3)
            result = coded_block(&s, type == 1);
        else
            result = UZ_DATA;
        if (s.eof)
            return UZ_INPUT;
        if (result)
            return result;
    } while (!final);
    if (s.next && write_chunk(context, window, s.next))
        return UZ_OUTPUT;
    return UZ_OK;
}
