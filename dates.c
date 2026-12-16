#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "hotel.h"

/*
 * dates.c - Date utilities for Modules 5, 7, and 9.
 *
 * parse_date - Parses a YYYY-MM-DD string and validates it (including leap years).
 * days_between - Returns the number of nights between two dates.
 *
 * PRECONDITION: days_between() must only be called with dates that have
 * passed parse_date(). It does not re-validate its arguments.
 *
 * Module 7 will extend availability to check date-range overlap
 * with existing bookings.
 */

/* Days in each month (non-leap year), indexed 0=Jan ... 11=Dec */
static const int days_in_month[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

/*
 * is_leap_year - Returns 1 if year is a leap year, 0 otherwise.
 *
 * A year is a leap year if:
 *   - divisible by 4, AND
 *   - NOT divisible by 100, UNLESS also divisible by 400
 */
static int is_leap_year(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

/*
 * month_days - Returns the number of days in month m of year y.
 *
 * Handles February specially for leap years (29 days instead of 28).
 */
static int month_days(int y, int m) {
    if (m == 2 && is_leap_year(y)) {
        return 29;
    }
    return days_in_month[m - 1];
}

/*
 * parse_date - Parses a date string in YYYY-MM-DD format.
 *
 * Parameters:
 *   s   - input string (null-terminated)
 *   y   - output year
 *   m   - output month
 *   d   - output day
 *
 * Returns:
 *   1 if the date is valid, 0 otherwise.
 *
 * Validates:
 *   - String length is exactly 10 characters
 *   - Dashes at positions 4 and 7 (0-indexed): YYYY-MM-DD
 *   - All other characters are digits
 *   - Year >= 1
 *   - Month 1-12
 *   - Day 1 to days_in_month(year, month) (leap year aware for Feb 29)
 *
 * Examples:
 *   "2024-02-29" -> valid (2024 is a leap year)
 *   "2023-02-29" -> invalid (2023 is not a leap year)
 *   "2024-02-30" -> invalid (February never has 30 days)
 *   "2024-13-01" -> invalid (month 13)
 */
int parse_date(const char *s, int *y, int *m, int *d) {
    int year, month, day;
    int len;

    if (s == NULL || y == NULL || m == NULL || d == NULL) {
        return 0;
    }

    len = (int)strlen(s);
    if (len != 10) {
        return 0;
    }

    /* Check dash positions: YYYY-MM-DD */
    if (s[4] != '-' || s[7] != '-') {
        return 0;
    }

    /* All non-dash characters must be digits */
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) {
            continue;
        }
        if (s[i] < '0' || s[i] > '9') {
            return 0;
        }
    }

    /* Parse the numeric components */
    year = (s[0] - '0') * 1000 + (s[1] - '0') * 100
         + (s[2] - '0') * 10  + (s[3] - '0');
    month = (s[5] - '0') * 10 + (s[6] - '0');
    day = (s[8] - '0') * 10 + (s[9] - '0');

    /* Validate ranges */
    if (year < 1 || month < 1 || month > 12) {
        return 0;
    }

    if (day < 1 || day > month_days(year, month)) {
        return 0;
    }

    *y = year;
    *m = month;
    *d = day;
    return 1;
}

/*
 * date_to_day_number - Converts a date to a cumulative day number.
 *
 * Uses a closed-form formula instead of a loop:
 *   Days from complete years before year y = (y-1)*365 + leap_years_count
 *   where leap_years_count = (y-1)/4 - (y-1)/100 + (y-1)/400
 *
 * Parameters:
 *   y, m, d - a valid date (must have passed parse_date)
 *
 * Returns:
 *   Cumulative day number (can be used to compare dates by subtraction).
 */
static long date_to_day_number(int y, int m, int d) {
    long total;
    int years_before = y - 1;

    /* Days from all complete years before this one (closed form) */
    total = (long)years_before * 365
          + (long)(years_before / 4)
          - (long)(years_before / 100)
          + (long)(years_before / 400);

    /* Days from all complete months before this one in the current year */
    for (int mo = 1; mo < m; mo++) {
        total += month_days(y, mo);
    }

    /* Days elapsed in the current month (day 1 means 0 days elapsed) */
    total += (d - 1);

    return total;
}

/*
 * days_between - Returns the number of nights between two dates.
 *
 * PRECONDITION: Both dates must have passed parse_date(). This function
 * does not validate its arguments.
 *
 * Parameters:
 *   y1, m1, d1 - start date (check-in)
 *   y2, m2, d2 - end date (check-out)
 *
 * Returns:
 *   Number of nights = days_between = end_date - start_date.
 *   Zero if both dates are the same.
 *   Negative if the end date is before the start date.
 *
 * Example:
 *   days_between(2024, 12, 1, 2024, 12, 5) returns 4 (4 nights).
 */
int days_between(int y1, int m1, int d1, int y2, int m2, int d2) {
    long start = date_to_day_number(y1, m1, d1);
    long end = date_to_day_number(y2, m2, d2);
    return (int)(end - start);
}

/*
 * today_date - Writes today's date as YYYY-MM-DD into out.
 *
 * If the HOTEL_TODAY environment variable is set and passes parse_date(),
 * that value is used instead (for deterministic testing). Otherwise the
 * system date from time()/localtime() is used.
 *
 * Parameters:
 *   out  - output buffer (must hold at least 11 bytes)
 *   size - size of the output buffer
 */
void today_date(char *out, size_t size) {
    const char *env_today;
    time_t now;
    struct tm *tm_info;
    int y, m, d;

    if (out == NULL || size < 11) {
        return;
    }

    env_today = getenv("HOTEL_TODAY");
    if (env_today != NULL && parse_date(env_today, &y, &m, &d)) {
        snprintf(out, size, "%04d-%02d-%02d", y, m, d);
        return;
    }

    if (env_today != NULL) {
        fprintf(stderr, "Warning: HOTEL_TODAY is invalid, using the system date.\n");
    }

    time(&now);
    tm_info = localtime(&now);
    if (tm_info != NULL) {
        snprintf(out, size, "%04d-%02d-%02d",
                 tm_info->tm_year + 1900, tm_info->tm_mon + 1, tm_info->tm_mday);
    } else {
        out[0] = '\0';
    }
}
