/* CP/M-86 VT52 logical console. Public domain. */
#include <curspriv.h>
#include <cpm.h>
#include "cpm86/keymode.h"

/* link unit */

/* VT100 ACS selectors index this IBM PC character map. Control-byte
 * pictograms use printable substitutes so the XIOS will not execute them. */
chtype acs_map[128] = {
    0, 1, 2, 3, 4, 5, 6, 7,
    8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23,
    24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35, 36, 37, 38, 39,
    40, 41, 42, '>', '<', '^', 'v', 47,
    0xdb, 49, 50, 51, 52, 53, 54, 55,
    56, 57, 58, 59, 60, 61, 62, 63,
    64, 65, 66, 67, 68, 69, 70, 71,
    72, 73, 74, 75, 76, 77, 78, 79,
    80, 81, 82, 83, 84, 85, 86, 87,
    88, 89, 90, 91, 92, 93, 94, 95,
    '*', 0xb1, 98, 99, 100, 101, 0xf8, 0xf1,
    0xb0, '#', 0xd9, 0xbf, 0xda, 0xc0, 0xc5, '-',
    '-', 0xc4, '-', '-', 0xc3, 0xb4, 0xc1, 0xc2,
    0xb3, 0xf3, 0xf2, 0xe3, '!', 0x9c, 0xf9, 127
};

static int early, reversed;

static void escape(int command)
{
    bdos(6, 27);
    bdos(6, command);
}

void PDC_gotoyx(int row, int col)
{
    escape('Y');
    bdos(6, row + 32);
    bdos(6, col + 32);
}

/* Direct console I/O takes FDh to FFh as input requests. BDOS 2 prints them,
 * but on CP/M-86 1.1 it also polls the keyboard: it swallows a waiting key
 * and obeys ^S. There, BDOS 50 calls the BIOS console output instead. */
static void put_char(unsigned ch)
{
    static struct { char function; int cx, dx; } conout = { 4 };

    if (ch < 0xfd)
        bdos(6, ch);
    else if (early)
    {
        conout.cx = ch;
        bdos(50, (int)&conout);
    }
    else
        bdos(2, ch);
}

void PDC_transform_line(int row, int col, int count, const chtype *cells)
{
    PDC_gotoyx(row, col);
    while (count--)
    {
        chtype cell = *cells++;
        int reverse = (cell & A_REVERSE) != 0;
        unsigned ch = (unsigned)(cell & A_CHARTEXT);

        if (reverse != reversed)
        {
            escape(reverse ? 'p' : 'q');
            reversed = reverse;
        }
        if ((cell & A_ALTCHARSET) && ch < 128)
            ch = acs_map[ch];
        if (ch < 32)
            ch = '?';
        put_char(ch);
    }
}

/* The console blanks itself much faster than it prints 1920 spaces. */
void PDC_clear_screen(void)
{
    escape('q');
    reversed = FALSE;
    escape('E');
}

int PDC_scr_open(void)
{
    early = (bdos(12, 0) & 255) == 0x22;
    SP->mono = TRUE;
    SP->audible = TRUE;
    SP->termattrs = A_REVERSE;
    PDC_reset_prog_mode();
    return OK;
}

void PDC_reset_prog_mode(void)
{
    cpm_key_mode(1);
    escape('w');                /* Disable wrapping at the right margin. */
    escape('q');
    reversed = FALSE;
}

void PDC_reset_shell_mode(void)
{
    escape('q');
    reversed = FALSE;
    cpm_key_mode(0);
    escape('v');
    escape(early ? 'm' : 'e');
}

void PDC_scr_close(void)
{
    PDC_reset_shell_mode();
    PDC_gotoyx(23, 0);
}

int PDC_curs_set(int visibility)
{
    int old = SP->visibility;
    if (visibility == 2)
        return ERR;
    escape(early ? (visibility ? 'm' : 'n') : (visibility ? 'e' : 'f'));
    SP->visibility = visibility;
    return old;
}

int PDC_get_rows(void) { return 24; }
int PDC_get_columns(void) { return 80; }
int PDC_get_cursor_mode(void) { return 1; }
int PDC_resize_screen(int rows, int cols) { return ERR; }
const char *PDC_sysname(void) { return "CP/M-86 VT52"; }
void PDC_beep(void) { bdos(6, 7); }
void PDC_doupdate(void) { }
void PDC_scr_free(void) { }
void PDC_set_title(const char *title) { }
void PDC_save_screen_mode(int slot) { }
void PDC_restore_screen_mode(int slot) { }
bool PDC_can_change_color(void) { return FALSE; }
int PDC_init_color(short c, short r, short g, short b) { return ERR; }
int PDC_color_content(short c, short *r, short *g, short *b) { return ERR; }
int PDC_set_blink(bool on) { return on ? ERR : OK; }
int PDC_set_bold(bool on) { return on ? ERR : OK; }
