/* CP/M-86 logical keyboard. Public domain. */
#include <curspriv.h>
#include <cpm.h>
#include <regs.h>
#include <x86.h>
#include "cpm86/keymode.h"

/* link unit */

static int concurrent, pending, ticks_per_second;
static union REGS regs;

/* On Concurrent systems the console belongs to a task. ESC 6 bypasses
 * function-key expansion there, ESC 7 restores it for the shell. */
void cpm_key_mode(int program)
{
    regs.x.cx = 12;
    sysint(0xe0, &regs, &regs);
    concurrent = (regs.h.ah & 5) != 0;
    pending = 0;
    if (concurrent)
    {
        if (program)
        {
            /* S_SYSDAT returns the segment in ES. The scheduler frequency
               is the byte at offset 51h of the Concurrent system data. */
            regs.x.cx = 154;
            sysint(0xe0, &regs, &regs);
            ticks_per_second = peekb(0x51, regs.x.es) & 255;
        }
        bdos(2, 27);
        bdos(2, program ? '6' : '7');
    }
}

static int navigation(int scan)
{
    switch (scan)
    {
    case 0x47: return KEY_HOME;
    case 0x48: return KEY_UP;
    case 0x49: return KEY_PPAGE;
    case 0x4b: return KEY_LEFT;
    case 0x4d: return KEY_RIGHT;
    case 0x4f: return KEY_END;
    case 0x50: return KEY_DOWN;
    case 0x51: return KEY_NPAGE;
    default:   return ERR;
    }
}

/* The next key, 0 when none waits, or ERR for a key that curses does not
 * report. The single-user IBM consoles expand some keys into text or swallow
 * them entirely. INT 16h preserves the scan code and the ASCII byte.
 * Concurrent returns F1 (3Bh) to Del (53h) as the scan code plus 80h. */
static int poll_key(void)
{
    int ch;
    if (concurrent)
    {
        ch = bdos(6, 255) & 255;
        return ch >= 0xbb && ch <= 0xd3 ? navigation(ch & 127) : ch;
    }
    regs.h.ah = 1;
    if (sysint(0x16, &regs, &regs) & 0x40)
        return 0;
    regs.h.ah = 0;
    sysint(0x16, &regs, &regs);
    return regs.h.al ? regs.h.al : navigation(regs.h.ah);
}

bool PDC_check_key(void)
{
    if (!pending)
        pending = poll_key();
    return pending != 0;
}

int PDC_get_key(void)
{
    int key = pending;
    pending = 0;
    SP->key_code = key >= KEY_MIN;
    return key ? key : ERR;
}

void PDC_flushinp(void)
{
    pending = 0;
    while (poll_key())
        ;
}

/* The Aztec CP/M clock has only second resolution and can be absent.
 * Concurrent can yield for scheduler ticks. The single-user IBM PC BIOS
 * counts timer interrupts at about 18.2 Hz and wraps at midnight. */
void PDC_napms(int ms)
{
    unsigned start, elapsed, ticks;
    if (ms <= 0)
        return;
    if (concurrent && ticks_per_second)
    {
        ticks = ((long)ms * ticks_per_second + 999) / 1000;
        bdos(141, ticks);
        return;
    }
    regs.x.ax = 0;
    ticks = ((long)ms * 18 + 999) / 1000;
    sysint(0x1a, &regs, &regs);
    start = regs.x.dx;
    do
    {
        regs.x.ax = 0;
        sysint(0x1a, &regs, &regs);
        elapsed = regs.x.dx - start;
    } while (elapsed < ticks);
}

void PDC_set_keyboard_binary(bool on) { }
bool PDC_has_mouse(void) { return FALSE; }
int PDC_mouse_set(void) { return ERR; }
int PDC_modifiers_set(void) { return ERR; }
int PDC_getclipboard(char **data, long *len) { return PDC_CLIP_ACCESS_ERROR; }
int PDC_setclipboard(const char *data, long len) { return PDC_CLIP_ACCESS_ERROR; }
int PDC_freeclipboard(char *data) { return PDC_CLIP_ACCESS_ERROR; }
int PDC_clearclipboard(void) { return PDC_CLIP_ACCESS_ERROR; }
