#ifndef SYLK_H
#define SYLK_H

#include "format.h"

/* File operations return NULL on success or a borrowed diagnostic; consume
 * it before the next operation. The caller supplies a checked CP/M filename
 * that fits the application's 16-byte filename buffer, including the NUL.
 * Saving to the last loaded/saved name checks its disk stamp before replacement. */
const char *save_sheet(char *name, const SheetLayout *layout, const NumberFormats *formats);
/* Success replaces the cells and layout and recalculates. The UI then calls
 * view_loaded to rebuild the panes. On failure the previous layout survives.
 * If restoring the previous cells also fails, the store is cleared and the
 * rollback file is retained for recovery. */
const char *load_sheet(char *name, SheetLayout *layout, NumberFormats *formats);

/* Translate into a separate buffer of capacity bytes including the NUL.
 * On import, row and col are the formula's origin for relative R1C1
 * references. Discard partial output on failure. */
enum { SYLK_READ, SYLK_WRITE, SYLK_READ_LEGACY };
int convert_expr(const char *source, char *out, unsigned capacity, int mode, int row, int col);
#endif
