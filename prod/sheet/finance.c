/* End-of-period cash flows. Payments out and receipts have opposite signs.
 * Evaluate the balance at the end with smaller weights to bound powers. */
#include <math.h>
#include "funcs.h"

typedef struct {
    double periods, payment, present, future;
    const double *flows;
    int count;
} CashFlow;

/* Recover log(1+r) when forming 1+r rounds away part or all of r. */
static double period_log(double rate)
{
    double q = 1 + rate;
    return q == 1 ? rate : log(q) * (rate / (q - 1));
}

static double growth(double rate, double n)
{
    if (fabs(rate) < 1E-8)
        return exp(n * period_log(rate));
    return pow(1 + rate, n);
}

/* For extreme horizons a power can exceed the double range even though its
 * cash coefficient is zero or small enough to leave a representable product. */
static double scaled_growth(double coefficient, double rate, double n)
{
    double magnitude;
    if (coefficient == 0)
        return 0;
    magnitude = exp(log(fabs(coefficient)) + n * period_log(rate));
    return coefficient < 0 ? -magnitude : magnitude;
}

/* The factor is (1 + rate)^n. Near zero, subtracting 1 loses the interest
 * term; the first two terms of the expansion retain it. Negative n is used
 * by the present-value calculation. */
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
        factor = growth(rate, -n);
        return cash->present + cash->future * factor -
               cash->payment * annuity(rate, -n, factor);
    }
    factor = growth(rate, n);
    return cash->present * factor + cash->payment * annuity(rate, n, factor) + cash->future;
}

/* Seek a sign change on either side of zero. For nonconventional cash
 * flows with several roots the first bracket found determines the result. */
static int rate_of(const CashFlow *cash, double *value)
{
    double lo = 0, hi = 0, left, right, step, trial, result;
    int i;
    left = right = balance(cash, 0.0);
    if (isnan(left))
        return 0;
    if (left == 0) {
        /* A zero balance identifies a zero rate unless every dated net
         * flow vanishes. At one period the payment and future coincide. */
        if (cash->present == 0) {
            if (cash->flows) {
                for (i = 0; i < cash->count && cash->flows[i] == 0; ++i)
                    ;
                if (i == cash->count)
                    return 0;
            } else if (cash->periods == 1 || (cash->payment == 0 && cash->future == 0))
                return 0;
        }
        *value = 0;
        return 1;
    }
    for (step = 0.01; step < 1e12; step *= 2) {
        trial = step;
        result = balance(cash, trial);
        if (isnan(result))
            return 0;
        /* A discounted residual can underflow to zero away from a root.
         * Retain the last nonzero endpoint until opposite signs bracket it. */
        if (result != 0 && (right < 0) != (result < 0)) {
            lo = hi;
            left = right;
            hi = trial;
            break;
        }
        if (result != 0) {
            hi = trial;
            right = result;
        }
        trial = -step / (1 + step);
        result = balance(cash, trial);
        if (isnan(result))
            return 0;
        if (result != 0 && (left < 0) != (result < 0)) {
            hi = lo;
            lo = trial;
            left = result;
            break;
        }
        if (result != 0) {
            lo = trial;
            left = result;
        }
    }
    if (step >= 1e12)
        return 0;
    for (i = 0; i < 54; ++i) {
        trial = (lo + hi) / 2;
        result = balance(cash, trial);
        if (isnan(result))
            return 0;
        if (result == 0 || trial == lo || trial == hi)
            break;
        if ((result < 0) == (left < 0))
            lo = trial;
        else
            hi = trial;
    }
    *value = trial;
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
    double rate = a[0], n = a[1], factor, payments, ratio, denominator, delta;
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
            denominator = a[2] * rate + a[1];
            if (denominator == 0)
                return 0;
            ratio = (a[1] - a[3] * rate) / denominator;
            if (ratio <= 0)
                return 0;
            /* Near unity, compute the change directly before taking the log. */
            if (ratio > 0.5 && ratio < 1.5) {
                delta = -(rate * a[2] + rate * a[3]) / denominator;
                *value = period_log(delta) / period_log(rate);
            } else
                *value = log(ratio) / period_log(rate);
        }
        return *value >= 0;
    }
    if (n <= 0)
        return 0;
    /* For positive rates the present-value equation uses a bounded
     * discount factor even when the future-value factor would overflow. */
    if (rate > 0 && (id == F_PV || id == F_PMT)) {
        factor = growth(rate, -n);
        payments = -annuity(rate, -n, factor);
        if (id == F_PV)
            *value = -(a[3] * factor + a[2] * payments);
        else if (payments != 0)
            *value = -(a[2] + a[3] * factor) / payments;
        else
            return 0;
        return 1;
    }
    factor = growth(rate, n);
    if ((id == F_FV && isinf(factor)) || (id == F_PV && factor == 0)) {
        double level = a[2] / rate;
        if (id == F_FV)
            *value = level - scaled_growth(a[3] + level, rate, n);
        else
            *value = scaled_growth(level - a[3], rate, -n) - level;
        return 1;
    }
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
