#ifndef FUNCS_H
#define FUNCS_H
/* Shared grammar for evaluation and SYLK translation. */
enum FnForm { FN_ONE, FN_TWO, FN_LIST, FN_COND, FN_SERIES };
enum FnId {
    F_SUM,
    F_AVG,
    F_MIN,
    F_MAX,
    F_COUNT,
    F_ABS,
    F_SQRT,
    F_SQR,
    F_SIN,
    F_COS,
    F_ATAN,
    F_EXP,
    F_LN,
    F_LOG,
    F_FACT,
    F_INT,
    F_NOT,
    F_TAN,
    F_ASIN,
    F_ACOS,
    F_EQ,
    F_GT,
    F_LT,
    F_AND,
    F_OR,
    F_MOD,
    F_ROUND,
    F_IF,
    F_LOOKUP,
    F_NPV
};
typedef struct {
    const char *name;
    int id, form;
} Function;
const Function *function_named(const char *name);
#endif
