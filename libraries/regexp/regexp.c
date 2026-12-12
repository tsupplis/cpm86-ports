/*
 * Copyright (c) 1980 Regents of the University of California.
 * All rights reserved.  The Berkeley software License Agreement
 * specifies the terms and conditions for redistribution.
 */
/* CP/M-86 adaptation of DiscoBSD libc's re_comp/re_exec matcher. */
#include <string.h>
#include "regexp.h"

#define ESIZE 512
#define NBRA 9
#define MAPSIZE 32

enum { END = 1, LITERAL, DOT, CLASS, EOL, OPEN, CLOSE, BACK };
#define STAR 128

typedef unsigned char byte;
/* Instruction widths indexed by the base opcode. */
static const byte widths[] = { 0, 1, 2, 1, MAPSIZE + 1, 1, 2, 2, 2 };

static byte code[ESIZE], anchored;
static const byte *begin[NBRA], *end[NBRA];

/* A starred atom is followed by a two-byte offset to the preceding star
 * and two unaligned text pointers (minimum and current end of its run).
 * Store pointers with memcpy. Even on the 8086 they need not be aligned.
 * All retry storage is charged to the pattern at compile time. */
#define NO_STAR ESIZE
#define SLOTS (2 + 2 * sizeof(const byte *))

static const char *invalid(message)
const char *message;
{
    code[0] = 0;
    return message;
}

const char *re_comp(pattern)
const char *pattern;
{
    register const byte *p = (const byte *)pattern;
    int used = 0, last = -1, prev = NO_STAR;
    int c, op, arg = 0, first, high, neg, i;
    int depth = 0, groups = 0, closed = 0;
    byte nest[NBRA], *map;

    if (!p || !*p)
        return code[0] ? 0 : "No previous regular expression";
    anchored = (*p == '^');
    p += anchored;
    while (*p) {
        c = *p++;
        if (c == '*' && last >= 0) {
            if (!(code[last] & STAR)) {
                if (used + SLOTS >= ESIZE)
                    goto too_long;
                code[last] |= STAR;
                code[used] = prev & 255;
                code[used + 1] = prev >> 8;
                used += SLOTS;
                prev = last;
            }
            continue;
        }
        op = LITERAL;
        arg = c;
        if (c == '.') op = DOT;
        else if (c == '$' && !*p) op = EOL;
        else if (c == '[') op = CLASS;
        else if (c == '\\') {
            c = *p++;
            if (!c) return invalid("Trailing backslash");
            arg = c;
            if (c == '(') {
                if (groups == NBRA) return invalid("Too many groups");
                op = OPEN;
                nest[depth++] = arg = groups++;
            } else if (c == ')') {
                if (!depth) return invalid("Unmatched close group");
                op = CLOSE;
                arg = nest[--depth];
                closed |= 1 << arg;
            } else if (c >= '1' && c <= '9') {
                op = BACK;
                arg = c - '1';
                if (!(closed & (1 << arg))) return invalid("Invalid backreference");
            }
        }
        if (used + widths[op] >= ESIZE)
            goto too_long;
        last = (op == OPEN || op == CLOSE || op == EOL) ? -1 : used;
        code[used++] = op;
        if (op == CLASS) {
            map = code + used;
            used += MAPSIZE;
            memset(map, 0, MAPSIZE);
            neg = (*p == '^');
            p += neg;
            /* A first ']' and a first or final '-' are literal members. */
            do {
                first = *p++;
                if (!first) return invalid("Missing ]");
                high = first;
                if (*p == '-' && p[1] && p[1] != ']') {
                    high = p[1];
                    p += 2;
                    if (high < first) return invalid("Descending range");
                }
                for (i = first; i <= high; ++i)
                    map[i >> 3] |= 1 << (i & 7);
            } while (*p != ']');
            ++p;
            if (neg)
                for (i = 0; i < MAPSIZE; ++i) map[i] ^= 255;
        } else if (widths[op] == 2)
            code[used++] = arg;
    }
    if (depth) return invalid("Unmatched open group");
    code[used] = END;
    return 0;
too_long:
    return invalid("Regular expression too long");
}

/* Return the next text position, or null on mismatch. Backreferences can
 * succeed without consuming a byte. A NUL never matches a consuming atom. */
static const byte *consume(atom, text)
const byte *atom, *text;
{
    const byte *p;
    int n = atom[1];
    switch (*atom & ~STAR) {
    case LITERAL: return *text == n ? text + 1 : 0;
    case DOT: return *text ? text + 1 : 0;
    case CLASS:
        return *text && (atom[1 + (*text >> 3)] & (1 << (*text & 7)))
               ? text + 1 : 0;
    default: /* BACK: compilation requires the group to have closed. */
        for (p = begin[n]; p != end[n]; ++p, ++text)
            if (*p != *text) return 0;
        return text;
    }
}

static int match(text)
const byte *text;
{
    register byte *pc = code;
    byte *slot;
    const byte *low, *next;
    int retry = NO_STAR, op;
    unsigned step;

    for (;;) {
        op = *pc;
        if (op & STAR) {
            low = text;
            while ((next = consume(pc, text)) != 0 && next != text)
                text = next;
            retry = pc - code;
            slot = pc + widths[op & ~STAR];
            memcpy(slot + 2, &low, sizeof(low));
            memcpy(slot + 2 + sizeof(low), &text, sizeof(text));
            pc = slot + SLOTS;
            continue;
        }
        switch (op) {
        case END: return 1;
        case EOL:
            if (!*text) { ++pc; continue; }
            break;
        case OPEN: begin[pc[1]] = text; pc += 2; continue;
        case CLOSE: end[pc[1]] = text; pc += 2; continue;
        default:
            next = consume(pc, text);
            if (next) { text = next; pc += widths[op]; continue; }
        }

        /* Shorten the most recent greedy run. Captures beyond that star
         * are set again before a later instruction can reference them. */
        for (;;) {
            if (retry == NO_STAR) return 0;
            pc = code + retry;
            op = *pc & ~STAR;
            slot = pc + widths[op];
            memcpy(&low, slot + 2, sizeof(low));
            memcpy(&text, slot + 2 + sizeof(low), sizeof(text));
            if (text != low) {
                step = op == BACK ? (unsigned)(end[pc[1]] - begin[pc[1]]) : 1;
                text -= step;
                memcpy(slot + 2 + sizeof(low), &text, sizeof(text));
                pc = slot + SLOTS;
                break;
            }
            retry = slot[0] | (slot[1] << 8);
        }
    }
}

int re_exec(text)
const char *text;
{
    const byte *p = (const byte *)text;
    if (!p || !code[0]) return -1;
    /* Leading .* already tries every possible start of the suffix. */
    if (anchored || code[0] == (DOT | STAR)) return match(p);
    do {
        if ((code[0] != LITERAL || *p == code[1]) && match(p)) return 1;
    } while (*p++);
    return 0;
}
