/* End-of-period cash flows. Payments out and receipts have opposite signs.
 * Evaluate the balance at the end with smaller weights to bound powers. */
#include <math.h>
#include "funcs.h"

typedef struct {
    double periods, payment, present, future;
    const double *flows;
    int count;
} CashFlow;

static double annuity(double rate, double n, double factor)
{
    if (rate == 0)
        return n;
    if (fabs(rate) * (fabs(n) + 1) < 0.000001)
        return n * (1 + (n - 1) * rate / 2);
    return (factor - 1) / rate;
}

static double balance(const CashFlow *cash, double rate)
{
    double q = 1 + rate, value, factor, n = cash->periods;
    int i;
    if (cash->flows) {
        if (rate < 0) {
            value = cash->present;
            for (i = 0; i < cash->count; ++i)
                value = value * q + cash->flows[i];
        } else {
            value = 0;
            for (i = cash->count - 1; i >= 0; --i)
                value = (value + cash->flows[i]) / q;
            value += cash->present;
        }
        return value;
    }
    if (rate > 0) {
        factor = pow(q, -n);
        return cash->present + cash->future * factor -
               cash->payment * annuity(rate, -n, factor);
    }
    factor = pow(q, n);
    return cash->present * factor + cash->payment * annuity(rate, n, factor) + cash->future;
}

/* Seek a sign change on either side of zero. For nonconventional cash
 * flows with several roots the first bracket found determines the result. */
static int rate_of(const CashFlow *cash, double *value)
{
    double lo = 0, hi = 0, left, right, step, trial, result;
    int i;
    left = right = balance(cash, 0);
    if (left == 0) {
        if (balance(cash, 0.1) == 0 && balance(cash, -0.1) == 0)
            return 0;
        *value = 0;
        return 1;
    }
    for (step = 0.01; step < 1e12; step *= 2) {
        trial = step;
        result = balance(cash, trial);
        if ((right < 0) != (result < 0) || result == 0) {
            lo = hi;
            left = right;
            hi = trial;
            break;
        }
        hi = trial;
        right = result;
        trial = -step / (1 + step);
        result = balance(cash, trial);
        if ((left < 0) != (result < 0) || result == 0) {
            hi = lo;
            lo = trial;
            left = result;
            break;
        }
        lo = trial;
        left = result;
    }
    if (step >= 1e12)
        return 0;
    for (i = 0; i < 54; ++i) {
        trial = (lo + hi) / 2;
        result = balance(cash, trial);
        if (result == 0 || trial == lo || trial == hi)
            break;
        if ((result < 0) == (left < 0))
            lo = trial;
        else
            hi = trial;
    }
    *value = left == 0 ? lo : trial;
    return 1;
}

int flow_rate(double initial, const double *flows, int count, double *value)
{
    CashFlow cash;
    cash.present = initial;
    cash.periods = count;
    cash.flows = flows;
    cash.count = count;
    return rate_of(&cash, value);
}

int finance_value(int id, const double *a, double *value)
{
    CashFlow cash;
    double rate = a[0], n = a[1], factor, payments, ratio;
    if (id == F_RATE) {
        if (a[0] <= 0)
            return 0;
        cash.periods = a[0];
        cash.payment = a[1];
        cash.present = a[2];
        cash.future = a[3];
        cash.flows = 0;
        return rate_of(&cash, value);
    }
    if (rate <= -1)
        return 0;
    if (id == F_PERIODS) {
        if (rate == 0) {
            if (a[1] == 0)
                return 0;
            *value = -(a[2] + a[3]) / a[1];
        } else {
            if (a[2] * rate + a[1] == 0)
                return 0;
            ratio = (a[1] - a[3] * rate) / (a[2] * rate + a[1]);
            if (ratio <= 0 || 1 + rate == 1)
                return 0;
            *value = log(ratio) / log(1 + rate);
        }
        return *value >= 0;
    }
    if (n <= 0)
        return 0;
    factor = pow(1 + rate, n);
    payments = annuity(rate, n, factor);
    if (id == F_FV)
        *value = -(a[3] * factor + a[2] * payments);
    else if (id == F_PV && factor != 0)
        *value = -(a[3] + a[2] * payments) / factor;
    else if (id == F_PMT && payments != 0)
        *value = -(a[2] * factor + a[3]) / payments;
    else
        return 0;
    return 1;
}
