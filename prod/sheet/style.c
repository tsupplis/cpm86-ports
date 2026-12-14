#include <string.h>
#include "overlay.h"

static int parse_style(const char *arg)
{
    int base;
    if (!strcmp(arg, "general"))
        return FMT_GENERAL;
    if (!strcmp(arg, "date"))
        return FMT_DATE;
    if (!strncmp(arg, "fixed ", 6)) {
        base = FMT_FIXED;
        arg += 6;
    } else if (!strncmp(arg, "percent ", 8)) {
        base = FMT_PERCENT;
        arg += 8;
    } else
        return 0;
    return *arg >= '0' && *arg <= '6' && !arg[1] ? base + *arg - '0' : 0;
}

const char *apply_style(StyleRequest *request)
{
    NumberFormats *formats = request->formats;
    const char *arg = request->arg;
    int top = request->top, bottom = request->bottom;
    int left = request->left, right = request->right;
    int whole = !strncmp(arg, "col ", 4);
    int style = parse_style(whole ? arg + 4 : arg);
    int r;
    if (!style)
        return "Format: [col] general, date, fixed 0..6, or percent 0..6";
    if (whole) {
        memset(formats->column + left, style, right - left + 1);
        top = 0;
        bottom = ROWS - 1;
        style = FMT_INHERIT;
    }
    for (r = top; r <= bottom; ++r)
        memset(formats->cell[r] + left, style, right - left + 1);
    return NULL;
}
