#include <string.h>
#include "funcs.h"

static const Function functions[] = {
    {"SUM", F_SUM, FN_LIST},
    {"AVERAGE", F_AVG, FN_LIST},
    {"MIN", F_MIN, FN_LIST},
    {"MAX", F_MAX, FN_LIST},
    {"COUNT", F_COUNT, FN_LIST},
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
    {"AND", F_AND, FN_TWO},
    {"OR", F_OR, FN_TWO},
    {"MOD", F_MOD, FN_TWO},
    {"ROUND", F_ROUND, FN_TWO},
    {"IF", F_IF, FN_COND},
    {"LOOKUP", F_LOOKUP, FN_SERIES},
    {"NPV", F_NPV, FN_SERIES},
};
const Function *function_named(const char *name)
{
    unsigned i;
    if (!strcmp(name, "AVG"))
        name = "AVERAGE";
    if (!strcmp(name, "ARCTAN"))
        name = "ATAN";
    for (i = 0; i < sizeof(functions) / sizeof(functions[0]); i++)
        if (!strcmp(name, functions[i].name))
            return &functions[i];
    return 0;
}
