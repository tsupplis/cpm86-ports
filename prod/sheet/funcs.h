#ifndef FUNCS_H
#define FUNCS_H
/* Shared grammar for evaluation and SYLK translation. */
enum FnForm {
    FN_RANGES,
    FN_CHOICE,
    FN_DATE,
    FN_FINANCE,
    FN_CONSTANT,
    FN_OPTIONAL_TWO,
    FN_ONE,
    FN_TWO,
    FN_LIST,
    FN_COND,
    FN_SERIES
};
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
    F_PI,
    F_TRUE,
    F_FALSE,
    F_DOTPROD,
    F_CHOOSE,
    F_VALUE,
    F_NA,
    F_ERROR,
    F_ISNA,
    F_ISERROR,
    F_MDY,
    F_VMDY,
    F_MONTH,
    F_DAY,
    F_YEAR,
    F_HMS,
    F_HOUR,
    F_MINUTE,
    F_SECOND,
    F_FV,
    F_PV,
    F_PMT,
    F_PERIODS,
    F_RATE,
    F_IRR,
    F_NPV
};
typedef struct {
    const char *name;
    int id, form;
} Function;
/* Look up an uppercase spelling or alias. The borrowed table entry supplies
 * the canonical name for export, the evaluator ID and the argument grammar.
 * Unknown names return NULL. */
const Function *function_named(const char *name);
/* Calendar and time functions return zero for an out-of-domain argument. */
int date_parts(double serial, int *year, int *month, int *day);
int date_value(int id, const double *args, double *value);
int finance_value(int id, const double *args, double *value);
int flow_rate(double initial, const double *flows, int count, double *value);
#endif
