#include <string.h>
#include "funcs.h"

/* The search is linear, so the most common names come first. */
static const Function functions[] = {
    {"SUM", F_SUM, FN_LIST},
    {"IF", F_IF, FN_COND},
    {"AVERAGE", F_AVG, FN_LIST},
    {"MIN", F_MIN, FN_LIST},
    {"MAX", F_MAX, FN_LIST},
    {"COUNT", F_COUNT, FN_LIST},
    {"ROUND", F_ROUND, FN_OPTIONAL_TWO},
    {"NA", F_NA, FN_CONSTANT},
    {"ERROR", F_ERROR, FN_CONSTANT},
    {"ISNA", F_ISNA, FN_ONE},
    {"ISERROR", F_ISERROR, FN_ONE},
    {"MDY", F_MDY, FN_DATE},
    {"VMDY", F_VMDY, FN_DATE},
    {"MONTH", F_MONTH, FN_DATE},
    {"DAY", F_DAY, FN_DATE},
    {"YEAR", F_YEAR, FN_DATE},
    {"HMS", F_HMS, FN_DATE},
    {"HOUR", F_HOUR, FN_DATE},
    {"MINUTE", F_MINUTE, FN_DATE},
    {"SECOND", F_SECOND, FN_DATE},
    {"FV", F_FV, FN_FINANCE},
    {"PV", F_PV, FN_FINANCE},
    {"PMT", F_PMT, FN_FINANCE},
    {"PERIODS", F_PERIODS, FN_FINANCE},
    {"RATE", F_RATE, FN_FINANCE},
    {"IRR", F_IRR, FN_SERIES},
    {"DOTPROD", F_DOTPROD, FN_RANGES},
    {"CHOOSE", F_CHOOSE, FN_CHOICE},
    {"VALUE", F_VALUE, FN_ONE},
    {"PI", F_PI, FN_CONSTANT},
    {"TRUE", F_TRUE, FN_CONSTANT},
    {"FALSE", F_FALSE, FN_CONSTANT},
    {"ABS", F_ABS, FN_ONE},
    {"SQRT", F_SQRT, FN_ONE},
    {"SQR", F_SQR, FN_ONE},
    {"SIN", F_SIN, FN_ONE},
    {"COS", F_COS, FN_ONE},
    {"ATAN", F_ATAN, FN_ONE},
    {"EXP", F_EXP, FN_ONE},
    {"LN", F_LN, FN_ONE},
    {"LOG", F_LOG, FN_ONE},
    {"FACT", F_FACT, FN_ONE},
    {"INT", F_INT, FN_ONE},
    {"NOT", F_NOT, FN_ONE},
    {"TAN", F_TAN, FN_ONE},
    {"ASIN", F_ASIN, FN_ONE},
    {"ACOS", F_ACOS, FN_ONE},
    {"EQ", F_EQ, FN_TWO},
    {"GT", F_GT, FN_TWO},
    {"LT", F_LT, FN_TWO},
    {"AND", F_AND, FN_LIST},
    {"OR", F_OR, FN_LIST},
    {"MOD", F_MOD, FN_TWO},
    {"LOOKUP", F_LOOKUP, FN_SERIES},
    {"NPV", F_NPV, FN_SERIES},
};
const Function *function_named(const char *name)
{
    unsigned i;
    if (!strcmp(name, "LOG10"))
        name = "LOG";
    if (!strcmp(name, "AVG"))
        name = "AVERAGE";
    if (!strcmp(name, "ARCTAN"))
        name = "ATAN";
    for (i = 0; i < sizeof(functions) / sizeof(functions[0]); i++)
        if (!strcmp(name, functions[i].name))
            return &functions[i];
    return 0;
}
