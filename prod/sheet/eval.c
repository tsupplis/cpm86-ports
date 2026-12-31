#include <stdio.h>
/* Evaluate from cached cells. Recalculation resolves ready formulas in
 * passes, so a long chain of cell references never nests C stack frames. */
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "sheet.h"
#include "formula.h"
#include "funcs.h"

/* status follows the value of the current expression. syntax_error is
 * sticky across the whole parse: IF can ignore a value error in its unused
 * branch, but a missing operand there still makes the formula invalid. */
typedef struct {
    const char *p;
    int status;
    int syntax_error;
} Parser;

static void spaces(Parser *p)
{
    while (*p->p == ' ')
        ++p->p;
}

static int take(Parser *p, int ch)
{
    spaces(p);
    if (*p->p != ch)
        return 0;
    ++p->p;
    return 1;
}

int number(const char *s, double *value)
{
    int sign = 1;
    if (*s == '-' || *s == '+') {
        if (*s == '-')
            sign = -1;
        ++s;
    }
    if (!formula_decimal(&s, value) || *s)
        return 0;
    *value *= sign;
    return 1;
}

static int address(Parser *p, int *row, int *col)
{
    spaces(p);
    if (*p->p == *LOST_REF && !strncmp(p->p, LOST_REF, sizeof(LOST_REF) - 1)) {
        p->p += sizeof(LOST_REF) - 1;
        p->status = BADREF;
        /* A valid dummy coordinate lets range-only functions finish parsing.
         * BADREF owns the result and propagates through dependent cells. */
        *row = *col = 0;
        return 1;
    }
    return formula_address(&p->p, row, col, NULL);
}

/* Combine strict operands independently of scan order. A known arithmetic
 * error determines the result; a missing value cannot settle a pending input. */
static int combined(int left, int right)
{
    if (left == READY || left == right)
        return right;
    if (right == READY)
        return left;
    if (left == BADREF || right == BADREF)
        return BADREF;
    if (left == INVALID || right == INVALID)
        return INVALID;
    if (left == PENDING || right == PENDING)
        return PENDING;
    return CIRCLE;
}

static double checked(Parser *p, double value)
{
    if (p->status == READY && (isinf(value) || isnan(value))) {
        p->status = INVALID;
        return 0;
    }
    return value;
}

static double reference(Parser *p, int row, int col)
{
    Cell c;
    if (p->status == BADREF)
        return 0;
    cell_get(row, col, &c);
    if (c.state != READY)
        p->status = combined(p->status, c.state);
    return c.value;
}

static double expression(Parser *p);

static int range_separator(Parser *p)
{
    spaces(p);
    return formula_range(&p->p);
}

/* A rectangle iterates in worksheet row order. Its size fits a 16-bit int. */
typedef struct {
    int row, col, width, count;
} Rect;

static int rectangle(Parser *p, Rect *rect)
{
    int lastrow, lastcol;
    if (!address(p, &rect->row, &rect->col) || !range_separator(p) ||
        !address(p, &lastrow, &lastcol) || lastrow < rect->row || lastcol < rect->col)
        return 0;
    rect->width = lastcol - rect->col + 1;
    rect->count = rect->width * (lastrow - rect->row + 1);
    return 1;
}

static double range_item(Parser *p, const Rect *rect, int i)
{
    return reference(p, rect->row + i / rect->width, rect->col + i % rect->width);
}

static double dot_product(Parser *p)
{
    Rect a, b;
    int i;
    double x, total = 0;
    if (!rectangle(p, &a) || !take(p, ',') || !rectangle(p, &b) || !take(p, ')')) {
        p->syntax_error = 1;
        return 0;
    }
    if (p->status == BADREF)
        return 0;
    if (a.count != b.count) {
        p->status = INVALID;
        return 0;
    }
    for (i = 0; i < a.count; ++i) {
        x = range_item(p, &a, i);
        total += x * range_item(p, &b, i);
    }
    return total;
}

static double choose(Parser *p)
{
    double index = expression(p), selected = 0, value;
    long n = 0;
    int state = p->status, chosen = UNAVAILABLE;
    const char *start;
    Rect rect;
    if (!take(p, ',')) {
        p->syntax_error = 1;
        return 0;
    }
    do {
        start = p->p;
        p->status = READY;
        if (rectangle(p, &rect)) {
            if (index > n && index <= n + rect.count && index == floor(index)) {
                selected = range_item(p, &rect, (int)(index - n - 1));
                chosen = p->status;
            }
            n += rect.count;
        } else {
            p->p = start;
            value = expression(p);
            if (++n == index) {
                selected = value;
                chosen = p->status;
            }
        }
    } while (take(p, ','));
    if (!take(p, ')'))
        p->syntax_error = 1;
    p->status = state == READY ? chosen : state;
    return selected;
}

/* A list may count the same range repeatedly. Its total can exceed 32767
 * even though each individual rectangle fits a 16-bit int. */
typedef struct {
    long count, nonzero;
    double sum, extreme;
} Tally;

/* Each function pays only for the arithmetic it needs. */
static void tally(Tally *t, int id, double v)
{
    if (id == F_SUM || id == F_AVG)
        t->sum += v;
    else if (id == F_AND || id == F_OR) {
        if (v != 0)
            ++t->nonzero;
    } else if (id != F_COUNT && (!t->count || (id == F_MIN ? v < t->extreme : v > t->extreme)))
        t->extreme = v;
    ++t->count;
}

/* A bare range argument streams occupied numeric cells; expressions
 * contribute a single value. Labels and blanks do not affect averages. */
static double aggregate(Parser *p, int id)
{
    const char *start;
    Cell cell;
    unsigned cursor;
    int r, c, r2, c2;
    Tally t;
    memset(&t, 0, sizeof(t));
    do {
        spaces(p);
        start = p->p;
        if (address(p, &r, &c) && range_separator(p) && address(p, &r2, &c2) && r <= r2 &&
            c <= c2) {
            if (p->status == BADREF)
                continue;
            for (; r <= r2; r++) {
                cursor = 0;
                while (cell_next(r, &cursor, &cell)) {
                    if (cell.col > c2)
                        break;
                    if (cell.col < c || cell.kind == LABEL)
                        continue;
                    if (cell.state != READY)
                        p->status = combined(p->status, cell.state);
                    tally(&t, id, cell.value);
                }
            }
        } else {
            p->p = start;
            /* A lone reference follows the same blank/label rules as a range. */
            if (address(p, &r, &c)) {
                spaces(p);
                if ((*p->p == ',' || *p->p == ')') && p->status != BADREF) {
                    cell_get(r, c, &cell);
                    if ((cell.kind == BLANK || cell.kind == LABEL) && id != F_AND &&
                        id != F_OR)
                        continue;
                }
            }
            p->p = start;
            tally(&t, id, expression(p));
        }
    } while (take(p, ','));
    if (!take(p, ')'))
        p->syntax_error = 1;
    if (p->status == BADREF)
        return 0;
    if (id == F_AND)
        return t.nonzero == t.count;
    if (id == F_OR)
        return t.nonzero != 0;
    if (id == F_COUNT)
        return t.count;
    if (id == F_MIN || id == F_MAX)
        return t.extreme;
    if (id == F_SUM)
        return t.sum;
    if (t.count)
        return t.sum / t.count;
    p->status = INVALID;
    return 0;
}

/* VisiCalc LOOKUP scans a sorted row or column and returns the adjacent
 * result for the last key <= target. NPV discounts the first flow once. */
static double series(Parser *p, double arg, int id)
{
    Cell cell;
    int r, c, r2, c2, vertical, match_row = -1, match_col = 0;
    double factor = 1, sum = 0, offset = 1, *flows = NULL;
    int lookup = id == F_LOOKUP, count = 0;
    if (!address(p, &r, &c) || !range_separator(p) || !address(p, &r2, &c2) || r > r2 || c > c2) {
        p->syntax_error = 1;
        return 0;
    }
    if (lookup && take(p, ','))
        offset = expression(p);
    if (!take(p, ')')) {
        p->syntax_error = 1;
        return 0;
    }
    vertical = (c == c2);
    if (p->status != READY)
        return 0;
    /* Mixed-reference copies can widen a series into a rectangle. The
     * expression still has valid SYLK syntax and can be saved and edited. */
    if ((!vertical && r != r2) || (id == F_NPV && arg <= -1) ||
        (lookup &&
         (offset != floor(offset) || (vertical ? c + offset < 0 || c + offset >= COLS
                                               : r + offset < 0 || r + offset >= ROWS)))) {
        p->status = INVALID;
        return 0;
    }
    if (id == F_IRR) {
        flows = malloc(sizeof(double) * (vertical ? r2 - r + 1 : c2 - c + 1));
        if (!flows) {
            p->status = INVALID;
            return 0;
        }
    }
    while (r <= r2 && c <= c2) {
        cell_get(r, c, &cell);
        if (cell.state != READY)
            p->status = combined(p->status, cell.state);
        if (lookup) {
            if (cell.kind != BLANK && cell.kind != LABEL) {
                if (cell.value > arg)
                    break;
                match_row = vertical ? r : r + (int)offset;
                match_col = vertical ? c + (int)offset : c;
            }
        } else if (flows) {
            flows[count++] = cell.kind == LABEL ? 0 : cell.value;
        } else {
            factor /= 1 + arg;
            if (cell.kind != LABEL)
                sum += cell.value * factor;
        }
        if (vertical)
            r++;
        else
            c++;
    }
    if (flows) {
        if (p->status == READY && !flow_rate(arg, flows, count, &sum))
            p->status = INVALID;
        free(flows);
    }
    if (lookup) {
        if (match_row >= 0)
            return reference(p, match_row, match_col);
        if (p->status == READY)
            p->status = UNAVAILABLE;
    }
    return sum;
}

static double scalar(Parser *p, int id, double x, double y)
{
    int i;
    double sum, z;
    if (id == F_VALUE)
        return x;
    if (id == F_INT)
        return floor(x);
    if (id == F_NOT)
        return !x;
    if (id == F_TAN)
        return tan(x);
    if (id == F_ABS)
        return fabs(x);
    if (id == F_SQR)
        return x * x;
    if (id == F_SQRT && x >= 0)
        return sqrt(x);
    if (id == F_SIN)
        return sin(x);
    if (id == F_ASIN && fabs(x) <= 1)
        return asin(x);
    if (id == F_ACOS && fabs(x) <= 1)
        return acos(x);
    if (id == F_COS)
        return cos(x);
    if (id == F_ATAN)
        return atan(x);
    if (id == F_EXP && x < 710)
        return exp(x);
    if (id == F_LN && x > 0)
        return log(x);
    if (id == F_LOG && x > 0)
        return log10(x);
    if (id == F_FACT && x >= 0 && x <= 170 && floor(x) == x) {
        sum = 1;
        for (i = 2; i <= (int)x; ++i)
            sum *= i;
        return sum;
    }
    if (id == F_GT)
        return x > y;
    if (id == F_LT)
        return x < y;
    if (id == F_EQ)
        return x == y;
    if (id == F_MOD && y != 0)
        return x - y * floor(x / y);
    if (id == F_ROUND && fabs(y) <= 15 && y == floor(y)) {
        z = pow(10.0, y);
        return (x < 0 ? -1 : 1) * floor(fabs(x) * z + 0.5) / z;
    }
    p->status = INVALID;
    return 0;
}

/* Calendar calls take one to three numeric arguments. The seconds field of
 * HMS defaults to zero. A pending dependency is resolved on the next pass. */
static double calendar_call(Parser *p, int id)
{
    double args[3], value = 0;
    int count = 0;
    do {
        if (count == 3) {
            p->syntax_error = 1;
            return 0;
        }
        args[count++] = expression(p);
    } while (take(p, ','));
    if (id == F_HMS && count == 2)
        args[count++] = 0;
    if (!take(p, ')') || count != (id == F_HMS || id == F_MDY || id == F_VMDY ? 3 : 1))
        p->syntax_error = 1;
    else if (p->status == READY && !date_value(id, args, &value))
        p->status = INVALID;
    return value;
}

/* IBM finance calls accept @NA for an omitted cash-flow argument.
 * Preserve the status of required inputs and of surrounding expressions. */
static double financial_call(Parser *p, int id)
{
    int count = 0, supplied = 0, state = p->status;
    int required = id == F_RATE || id == F_PERIODS ? 1 : 2;
    double args[4], value = 0;
    do {
        if (count == 4) {
            p->syntax_error = 1;
            return 0;
        }
        p->status = READY;
        args[count] = expression(p);
        if (p->status == UNAVAILABLE && count >= required)
            args[count] = 0;
        else {
            ++supplied;
            state = combined(state, p->status);
        }
        ++count;
    } while (take(p, ','));
    p->status = state;
    if (!take(p, ')') || count < 3)
        p->syntax_error = 1;
    else if (p->status == READY) {
        if (count == 3)
            args[3] = 0;
        if (supplied < 3 || !finance_value(id, args, &value))
            p->status = INVALID;
    }
    return value;
}

/* Syntax is checked in every branch. Only the chosen IF branch contributes
 * pending dependencies or arithmetic errors to the result. */
static double call_function(Parser *p, const Function *fn)
{
    double x, y = 0, z;
    int condition, yes, no;
    if (fn->form == FN_RANGES)
        return dot_product(p);
    if (fn->form == FN_CHOICE)
        return choose(p);
    if (fn->form == FN_FINANCE)
        return financial_call(p, fn->id);
    if (fn->form == FN_DATE)
        return calendar_call(p, fn->id);
    if (fn->id == F_ISNA || fn->id == F_ISERROR) {
        int prior = p->status;
        p->status = READY;
        expression(p);
        if (!take(p, ')'))
            p->syntax_error = 1;
        condition = p->status;
        p->status = prior;
        if (condition == PENDING || condition == CIRCLE)
            p->status = combined(prior, condition);
        return fn->id == F_ISNA ? condition == UNAVAILABLE : condition == INVALID || condition == BADREF;
    }
    if (fn->form == FN_LIST)
        return aggregate(p, fn->id);
    x = expression(p);
    if (fn->form == FN_OPTIONAL_TWO) {
        if (take(p, ','))
            y = expression(p);
    } else if (fn->form != FN_ONE) {
        if (!take(p, ',')) {
            p->syntax_error = 1;
            return 0;
        }
        if (fn->form == FN_SERIES)
            return series(p, x, fn->id);
        if (fn->form == FN_COND) {
            condition = p->status;
            p->status = READY;
            y = expression(p);
            yes = p->status;
            if (!take(p, ',')) {
                p->syntax_error = 1;
                return 0;
            }
            p->status = READY;
            z = expression(p);
            no = p->status;
            p->status = condition == READY ? (x ? yes : no) : condition;
            if (!take(p, ')'))
                p->syntax_error = 1;
            return x ? y : z;
        }
        y = expression(p);
    }
    if (!take(p, ')'))
        p->syntax_error = 1;
    if (p->syntax_error || p->status != READY)
        return 0;
    return scalar(p, fn->id, x, y);
}

static double atom(Parser *p)
{
    char fn[9];
    int row, col, lastrow, lastcol, i, j, n;
    const Function *function;
    double x, sum;
    spaces(p);
    if (take(p, '(')) {
        x = expression(p);
        if (!take(p, ')'))
            p->syntax_error = 1;
        return x;
    }
    if (formula_decimal(&p->p, &x))
        return x;
    if (address(p, &row, &col)) {
        if (!take(p, '~') && !range_separator(p))
            return reference(p, row, col);
        if (address(p, &lastrow, &lastcol) && lastrow >= row && lastcol >= col) {
            sum = 0;
            for (i = row; i <= lastrow; ++i)
                for (j = col; j <= lastcol; ++j)
                    sum += reference(p, i, j);
            return sum;
        }
    } else if (isalpha(*p->p) || take(p, '@')) {
        n = 0;
        while (isalnum(*p->p) && n < 8)
            fn[n++] = toupper(*p->p++);
        fn[n] = 0;
        function = function_named(fn);
        if (function && function->form == FN_CONSTANT) {
            if (take(p, '(') && !take(p, ')'))
                p->syntax_error = 1;
            if (function->id == F_ERROR)
                p->status = INVALID;
            if (function->id == F_NA && p->status == READY)
                p->status = UNAVAILABLE;
            return function->id == F_PI ? 3.141592653589793 : function->id == F_TRUE;
        }
        if (function && take(p, '('))
            return call_function(p, function);
    }
    p->syntax_error = 1;
    return 0;
}

/* Exponents take a unary expression on the right, giving 2^3^2 = 2^(3^2)
 * and allowing 2^-3. A leading sign applies after the power in -2^2. */
static double unary(Parser *p)
{
    double x, y;
    int prior = p->status;
    if (take(p, '-'))
        return -unary(p);
    if (take(p, '+'))
        return unary(p);
    p->status = READY;
    x = checked(p, atom(p));
    if (take(p, '^')) {
        y = unary(p);
        if (p->status == READY) {
            if ((x == 0 && y < 0) || (x < 0 && y != floor(y)))
                p->status = INVALID;
            else
                x = checked(p, pow(x, y));
        }
    }
    p->status = combined(prior, p->status);
    return x;
}

static double product(Parser *p)
{
    int prior = p->status;
    double x, y;
    p->status = READY;
    x = unary(p);
    for (;;) {
        if (take(p, '*'))
            x = checked(p, x * unary(p));
        else if (take(p, '/')) {
            y = unary(p);
            if (p->status == READY) {
                if (y == 0)
                    p->status = INVALID;
                else
                    x = checked(p, x / y);
            }
        } else
            break;
    }
    p->status = combined(prior, p->status);
    return x;
}

static double addition(Parser *p)
{
    int prior = p->status;
    double x;
    p->status = READY;
    x = product(p);
    for (;;) {
        if (take(p, '+'))
            x = checked(p, x + product(p));
        else if (take(p, '-'))
            x = checked(p, x - product(p));
        else
            break;
    }
    p->status = combined(prior, p->status);
    return x;
}

/* Comparisons bind below arithmetic. A second comparison requires parentheses. */
static double expression(Parser *p)
{
    double left = addition(p), right;
    int op, equal, unequal;
    spaces(p);
    op = *p->p;
    if (op != '<' && op != '>' && op != '=')
        return left;
    ++p->p;
    equal = op != '=' && *p->p == '=';
    unequal = op == '<' && *p->p == '>';
    if (equal || unequal)
        ++p->p;
    right = addition(p);
    if (unequal)
        return left != right;
    if (op == '=')
        return left == right;
    if (op == '<')
        return equal ? left <= right : left < right;
    return equal ? left >= right : left > right;
}

int calc_expr(const char *text, double *value)
{
    Parser p;
    p.p = text;
    p.status = READY;
    p.syntax_error = 0;
    *value = expression(&p);
    spaces(&p);
    if (*p.p || p.syntax_error || (p.status == READY && (isinf(*value) || isnan(*value))))
        return INVALID;
    return p.status;
}

int formula_syntax(const char *text)
{
    Parser p;
    p.p = text;
    p.status = READY;
    p.syntax_error = 0;
    expression(&p);
    spaces(&p);
    return !p.syntax_error && !*p.p;
}

int set_has(const CellSet *set, int row, int col)
{
    return set->bits[row][col >> 3] >> (col & 7) & 1;
}

static void set_add(CellSet *set, int row, int col)
{
    set->bits[row][col >> 3] |= 1 << (col & 7);
}

/* Whether a formula text names a cell of the set, alone or in a range. An
 * exponent such as 1E5 can pass for an address, which only costs time. */
static int depends(const char *s, const CellSet *set)
{
    int row, col, lastrow, lastcol, r, c, n;
    const char *p;
    char word[9];
    while (*s) {
        if (formula_address(&s, &row, &col, NULL)) {
            lastrow = row;
            lastcol = col;
            for (p = s; *p == ' '; ++p)
                ;
            if (*p == '~' || formula_range(&p)) {
                while (*p == '~' || *p == ' ')
                    ++p;
                if (formula_address(&p, &lastrow, &lastcol, NULL))
                    s = p;
            }
            for (r = row; r <= lastrow; ++r)
                for (c = col; c <= lastcol; ++c)
                    if (set_has(set, r, c))
                        return 1;
        } else if (isalpha(*s)) {
            for (n = 0; isalnum(*s); ++s)
                if (n < 8)
                    word[n++] = toupper(*s);
            word[n] = 0;
            /* The result cell is at an offset that is known only on evaluation. */
            if (!strcmp(word, "LOOKUP"))
                return 1;
        } else
            ++s;
    }
    return 0;
}

enum SweepKind { MARK_ALL, MARK_DEPENDENTS, EVALUATE, MARK_CYCLES };

/* Visit every formula once and return the number whose state changed. Rows
 * run in reverse on request, which resolves chains running either way
 * without a dependency graph. Set is used only by MARK_DEPENDENTS. */
static int sweep(int kind, int reverse, CellSet *set)
{
    int row, index, state, changed = 0;
    unsigned cursor, pos;
    Cell c;
    double value;
    for (index = 0; index < ROWS; ++index) {
        row = reverse ? ROWS - 1 - index : index;
        cursor = 0;
        for (;;) {
            pos = cursor;
            if (!cell_next(row, &cursor, &c))
                break;
            if (c.kind != FORMULA)
                continue;
            value = 0;
            state = PENDING;
            if (kind == MARK_DEPENDENTS) {
                if (c.state == PENDING || (!set_has(set, row, c.col) && !depends(c.text, set)))
                    continue;
                set_add(set, row, c.col);
            } else if (kind != MARK_ALL) {
                if (c.state != PENDING)
                    continue;
                state = kind == MARK_CYCLES ? CIRCLE : calc_expr(c.text, &value);
                if (state == PENDING)
                    continue;
            }
            cell_result(row, pos, state, value);
            ++changed;
        }
    }
    return changed;
}

/* A sweep can settle both values and errors. If one settles nothing, all
 * remaining pending cells depend on a cycle, directly or indirectly. Mark
 * them together so the display has no pending results. */
static void settle(int pending)
{
    int reverse = 0, settled;
    while (pending) {
        settled = sweep(EVALUATE, reverse, NULL);
        if (!settled)
            settled = sweep(MARK_CYCLES, 0, NULL);
        pending -= settled;
        reverse = !reverse;
    }
}

void recalc(void)
{
    settle(sweep(MARK_ALL, 0, NULL));
}

void recalc_cell(int row, int col, CellSet *changed)
{
    int reverse = 0, marked, pending = 0;
    set_add(changed, row, col);
    do {
        marked = sweep(MARK_DEPENDENTS, reverse, changed);
        pending += marked;
        reverse = !reverse;
    } while (marked);
    settle(pending);
}
