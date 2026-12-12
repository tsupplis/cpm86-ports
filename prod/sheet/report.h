#ifndef REPORT_H
#define REPORT_H
#include "format.h"

/* Export ordered, inclusive bounds. The current worksheet name may be empty.
 * Return NULL on success or a borrowed diagnostic; worksheet state is read-only. */
const char *print_range(const char *name, const char *worksheet, const SheetLayout *layout,
                        const NumberFormats *formats, int top, int left, int bottom, int right);
#endif
