/* HP-GL/2 PE, HP technical reference chapter 20, tables 20-22 to 20-25.
 * Decode directly from the scanner so a path can span any number of
 * disk records. Pen state and polygon policy belong to the interpreter. */
#include "pe.h"

#define PEN_UP 1
#define ABSOLUTE 2

void pe_start(pe_t *pe)
{
    pe->bits = 6;
    pe->scale = 1.0;
    pe->flags = 0;
}

/* The low digit arrives first. Its low bit is a sign, including for
 * flag values. Check the last partial digit before shifting on 8086. */
static long number(scan_t *s, int bits, int c)
{
    unsigned long raw = 0;
    int shift = 0, digit, last = bits == 5 ? 95 : 191;

    while (!s->error) {
        if (bits == 5) c &= 127;
        if ((c & 127) < 63) {
            s->error = "Incomplete PE number";
            break;
        }
        digit = c >= last ? c - last : c - 63;
        if (shift >= 32 || (unsigned long)digit > (~0UL >> shift)) {
            s->error = "PE number out of range";
            break;
        }
        raw |= (unsigned long)digit << shift;
        if (c >= last) {
            if (raw > 0x7fffffffUL && raw != 0x80000001UL) {
                s->error = "PE number out of range";
                break;
            }
            return raw & 1 ? -(long)(raw >> 1) : (long)(raw >> 1);
        }
        shift += bits;
        c = scan_pe_byte(s);
    }
    return 0;
}

/* The radix and fractional shift persist until the semicolon. In
 * contrast, '<' and '=' apply to just the next pair, even if a pen
 * selection occurs between the flag and the point. */
int pe_next(pe_t *pe, scan_t *s)
{
    int c, flag;
    long value;

    while (!s->error) {
        c = scan_pe_byte(s);
        if (s->error) break;
        flag = c & 127;
        if (flag == ';') {
            if (pe->flags) s->error = "Missing PE point";
            break;
        }
        if (flag == '7') pe->bits = 5;
        else if (flag == '<') pe->flags |= PEN_UP;
        else if (flag == '=') pe->flags |= ABSOLUTE;
        else if (flag == ':' || flag == '>') {
            value = number(s, pe->bits, scan_pe_byte(s));
            if (s->error) break;
            if (flag == ':') {
                if (value < 0 || value > 255) {
                    s->error = "Invalid PE pen";
                    break;
                }
                pe->pen = (int)value;
                return PE_PEN;
            }
            if (value < -26 || value > 26) {
                s->error = "Invalid PE precision";
                break;
            }
            if (value < 0) pe->scale = (double)(1L << (int)-value);
            else pe->scale = 1.0 / (1L << (int)value);
        } else {
            pe->x = number(s, pe->bits, c) * pe->scale;
            if (s->error) break;
            pe->y = number(s, pe->bits, scan_pe_byte(s)) * pe->scale;
            if (s->error) break;
            pe->down = !(pe->flags & PEN_UP);
            pe->absolute = (pe->flags & ABSOLUTE) != 0;
            pe->flags = 0;
            return PE_POINT;
        }
    }
    return PE_END;
}
