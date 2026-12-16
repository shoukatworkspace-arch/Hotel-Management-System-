#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hotel.h"

/*
 * reports.c - Module 11: Reports and Statistics (admin only).
 *
 * Purpose:
 *   Provides read-only reports and statistics from the admin dashboard
 *   (option 5 "Reports", no second login). No report writes any data file.
 *
 * Quality rules:
 *   - fgets/strtol only (via read_line / read_int), no scanf / atoi
 *   - Prototypes in include/hotel.h
 *   - #include "hotel.h"
 *   - No globals
 *   - Static helpers
 *   - int cents only; money displayed with format_money
 *   - snprintf plus %-N.Ns columns
 *   - One statement per line
 *   - No passwords printed anywhere
 *   - Warnings print only line numbers (produced by load functions)
 *   - Each report loads what it needs and refuses if any load fails
 */

/* Forward declarations */
static void report_occupancy_today(void);
static void report_revenue_by_date_range(void);
static void report_outstanding_balances(void);
static void report_booking_statistics(void);
static void report_room_performance(void);

/*
 * read_date - Reads and validates a YYYY-MM-DD date from stdin.
 *
 * Returns:
 *   1  - a valid date was read into y, m, d
 *   0  - EOF / input stream closed
 *  -1  - input too long or not a valid date
 */
static int read_date(const char *prompt, int *y, int *m, int *d) {
    char buf[16];
    int r;

    printf("%s", prompt);
    r = read_line(buf, sizeof(buf));
    if (r == 0) {
        return 0;
    }
    if (r == -1) {
        return -1;
    }
    if (!parse_date(buf, y, m, d)) {
        return -1;
    }
    return 1;
}

/*
 * safe_add_long - Adds value to *acc with overflow detection.
 *
 * Returns 1 on success, 0 on overflow (value is positive only).
 */
static int safe_add_long(long *acc, long value) {
    long result;

    result = *acc + value;
    if (value > 0 && result < *acc) {
        return 0;
    }
    *acc = result;
    return 1;
}

/*
 * reports_module - Entry point for the reports submenu.
 *
 * Shows: Occupancy today, Revenue by date range, Outstanding balances,
 * Booking statistics, Room performance, Back.
 */
void reports_module(void) {
    int choice;
    int running = 1;

    while (running) {
        printf("\n---------- REPORTS ----------\n");
        printf("1. Occupancy today\n");
        printf("2. Revenue by date range\n");
        printf("3. Outstanding balances\n");
        printf("4. Booking statistics\n");
        printf("5. Room performance\n");
        printf("6. Back to admin panel\n");
        printf("-----------------------------\n");

        if (read_int("Enter your choice: ", 1, 6, &choice) == 0) {
            printf("Input stream closed. Returning to admin panel...\n");
            running = 0;
            continue;
        }

        switch (choice) {
            case 1:
                report_occupancy_today();
                break;
            case 2:
                report_revenue_by_date_range();
                break;
            case 3:
                report_outstanding_balances();
                break;
            case 4:
                report_booking_statistics();
                break;
            case 5:
                report_room_performance();
                break;
            case 6:
                running = 0;
                printf("Returning to admin panel...\n");
                break;
            default:
                printf("Invalid option. Please choose 1-6.\n");
                break;
        }
    }
}

/*
 * report_occupancy_today - Snapshot of room status counts.
 *
 * Logic:
 *   1. Load all rooms. Refuse if load fails.
 *   2. Count total, occupied, available, maintenance.
 *   3. Occupancy percent = occupied * 100 / (total - maintenance),
 *      integer division, "n/a" when denominator is 0.
 */
static void report_occupancy_today(void) {
    Room rooms[MAX_ROOMS];
    int room_count = 0;
    int i;
    int total = 0;
    int occupied = 0;
    int available = 0;
    int maintenance = 0;
    int denom = 0;
    int percent = 0;

    if (!load_rooms(rooms, &room_count)) {
        printf("Report refused: room data could not be loaded.\n");
        return;
    }

    for (i = 0; i < room_count; i++) {
        total++;
        if (rooms[i].status == ROOM_OCCUPIED) {
            occupied++;
        } else if (rooms[i].status == ROOM_AVAILABLE) {
            available++;
        } else if (rooms[i].status == ROOM_MAINTENANCE) {
            maintenance++;
        }
    }

    denom = total - maintenance;
    if (denom > 0) {
        percent = (occupied * 100) / denom;
    }

    printf("\n----- Occupancy Today -----\n");
    printf("Total rooms:   %d\n", total);
    printf("Occupied:      %d\n", occupied);
    printf("Available:     %d\n", available);
    printf("Maintenance:   %d\n", maintenance);
    if (denom <= 0) {
        printf("Occupancy:     n/a\n");
    } else {
        printf("Occupancy:     %d%%\n", percent);
    }
}

/*
 * report_revenue_by_date_range - Sums payments within an inclusive date range.
 *
 * Logic:
 *   1. Load all payments. Refuse if load fails.
 *   2. Read start and end dates with read_date / parse_date.
 *   3. Reject if end is before start or range exceeds 366 days.
 *   4. For each payment whose date falls in [start, end], add its amount to
 *      the method total (Cash / Card / Online) and the grand total, with
 *      overflow protection. Count qualifying payments.
 *   5. Print per-method totals, grand total, and payment count.
 */
static void report_revenue_by_date_range(void) {
    Payment payments[MAX_PAYMENTS];
    int payment_count = 0;
    int i;
    int rc;
    int y1, m1, d1;
    int y2, m2, d2;
    int diff;
    long cash_total = 0;
    long card_total = 0;
    long online_total = 0;
    long grand_total = 0;
    int payments_in_range = 0;
    char money_buf[32];

    if (!load_payments(payments, MAX_PAYMENTS, &payment_count)) {
        printf("Report refused: payment data could not be loaded.\n");
        return;
    }

    rc = read_date("Enter start date (YYYY-MM-DD): ", &y1, &m1, &d1);
    if (rc == 0) {
        printf("Input stream closed.\n");
        return;
    }
    if (rc == -1) {
        printf("Invalid start date.\n");
        return;
    }

    rc = read_date("Enter end date (YYYY-MM-DD): ", &y2, &m2, &d2);
    if (rc == 0) {
        printf("Input stream closed.\n");
        return;
    }
    if (rc == -1) {
        printf("Invalid end date.\n");
        return;
    }

    diff = days_between(y1, m1, d1, y2, m2, d2);
    if (diff < 0) {
        printf("End date must be on or after start date.\n");
        return;
    }
    if (diff > 366) {
        printf("Date range must not exceed 366 days.\n");
        return;
    }

    for (i = 0; i < payment_count; i++) {
        int py, pm, pd;
        int after_start;
        int before_end;
        long amount = payments[i].amount_cents;

        if (!parse_date(payments[i].date, &py, &pm, &pd)) {
            continue;
        }
        after_start = days_between(y1, m1, d1, py, pm, pd);
        before_end = days_between(py, pm, pd, y2, m2, d2);
        if (after_start < 0 || before_end < 0) {
            continue;
        }

        payments_in_range++;
        if (payments[i].method == PAY_CASH) {
            if (!safe_add_long(&cash_total, amount)) {
                printf("Report refused: revenue sum overflowed.\n");
                return;
            }
        } else if (payments[i].method == PAY_CARD) {
            if (!safe_add_long(&card_total, amount)) {
                printf("Report refused: revenue sum overflowed.\n");
                return;
            }
        } else if (payments[i].method == PAY_ONLINE) {
            if (!safe_add_long(&online_total, amount)) {
                printf("Report refused: revenue sum overflowed.\n");
                return;
            }
        }
        if (!safe_add_long(&grand_total, amount)) {
            printf("Report refused: revenue sum overflowed.\n");
            return;
        }
    }

    printf("\n----- Revenue by Date Range -----\n");
    printf("From: %04d-%02d-%02d\n", y1, m1, d1);
    printf("To:   %04d-%02d-%02d\n", y2, m2, d2);
    format_money(money_buf, sizeof(money_buf), cash_total);
    printf("Cash:     %s\n", money_buf);
    format_money(money_buf, sizeof(money_buf), card_total);
    printf("Card:     %s\n", money_buf);
    format_money(money_buf, sizeof(money_buf), online_total);
    printf("Online:   %s\n", money_buf);
    format_money(money_buf, sizeof(money_buf), grand_total);
    printf("Total:    %s\n", money_buf);
    printf("Payments: %d\n", payments_in_range);
}

/*
 * report_outstanding_balances - Lists bills with an unpaid balance.
 *
 * Logic:
 *   1. Load bills, payments, bookings, customers. Refuse if any load fails.
 *   2. For each bill, balance = total_cents - amount_paid. If balance > 0,
 *      print booking, guest, total, paid, balance. Add balance to grand total.
 *   3. For each completed booking with no bill, print "no bill".
 *   4. Print grand total of outstanding balances.
 */
static void report_outstanding_balances(void) {
    Bill bills[MAX_BILLS];
    int bill_count = 0;
    Payment payments[MAX_PAYMENTS];
    int payment_count = 0;
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    Customer customers[MAX_CUSTOMERS];
    int customer_count = 0;
    int i;
    int j;
    int found = 0;
    long grand_total_cents = 0;
    char money_buf[32];
    char guest[NAME_SIZE];
    char id_buf[16];

    if (!load_bills(bills, MAX_BILLS, &bill_count)) {
        printf("Report refused: bill data could not be loaded.\n");
        return;
    }
    if (!load_payments(payments, MAX_PAYMENTS, &payment_count)) {
        printf("Report refused: payment data could not be loaded.\n");
        return;
    }
    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Report refused: booking data could not be loaded.\n");
        return;
    }
    if (!load_customers(customers, &customer_count)) {
        printf("Report refused: customer data could not be loaded.\n");
        return;
    }

    printf("\n----- Outstanding Balances -----\n");
    printf("%-8.8s %-20.20s %-12s %-10s %-10s\n",
           "Booking", "Guest Name", "Total", "Paid", "Balance");
    printf("------------------------------------------------------------\n");

    for (i = 0; i < bill_count; i++) {
        long paid;
        long balance;

        paid = amount_paid(payments, payment_count, bills[i].booking_id);
        balance = (long)bills[i].total_cents - paid;
        if (balance <= 0) {
            continue;
        }
        found = 1;
        if (!find_customer_name(bills[i].customer_id, guest, sizeof(guest))) {
            snprintf(guest, sizeof(guest), "Unknown");
        }
        snprintf(id_buf, sizeof(id_buf), "%d", bills[i].booking_id);
        format_money(money_buf, sizeof(money_buf), (long)bills[i].total_cents);
        printf("%-8.8s %-20.20s %-12s ", id_buf, guest, money_buf);
        format_money(money_buf, sizeof(money_buf), paid);
        printf("%-10s ", money_buf);
        format_money(money_buf, sizeof(money_buf), balance);
        printf("%-10s Unpaid\n", money_buf);
        grand_total_cents += balance;
    }

    for (i = 0; i < booking_count; i++) {
        int has_bill = 0;

        if (bookings[i].status != BOOKING_COMPLETED) {
            continue;
        }
        for (j = 0; j < bill_count; j++) {
            if (bills[j].booking_id == bookings[i].booking_id) {
                has_bill = 1;
                break;
            }
        }
        if (has_bill) {
            continue;
        }
        found = 1;
        if (!find_customer_name(bookings[i].customer_id, guest, sizeof(guest))) {
            snprintf(guest, sizeof(guest), "Unknown");
        }
        snprintf(id_buf, sizeof(id_buf), "%d", bookings[i].booking_id);
        printf("%-8.8s %-20.20s %-12s %-10s %-10s\n",
               id_buf, guest, "-", "-", "no bill");
    }

    if (!found) {
        printf("No outstanding balances.\n");
    } else {
        format_money(money_buf, sizeof(money_buf), grand_total_cents);
        printf("Grand total outstanding: %s\n", money_buf);
    }
}

/*
 * report_booking_statistics - Counts bookings by status with rates.
 *
 * Logic:
 *   1. Load all bookings. Refuse if load fails.
 *   2. Count Active, Cancelled, Checked-in, Completed and total.
 *   3. Cancellation rate = cancelled * 100 / total (integer), "n/a" if 0.
 *   4. Average stay = sum of nights over non-cancelled bookings, rounded
 *      half-up to an integer, "n/a" if none.
 */
static void report_booking_statistics(void) {
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    int i;
    int active = 0;
    int cancelled = 0;
    int checked_in = 0;
    int completed = 0;
    int total = 0;
    int cancel_rate = 0;
    int non_cancelled = 0;
    long total_nights = 0;
    int avg_stay = 0;

    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Report refused: booking data could not be loaded.\n");
        return;
    }

    for (i = 0; i < booking_count; i++) {
        int y1, m1, d1;
        int y2, m2, d2;
        int nights;

        total++;
        if (bookings[i].status == BOOKING_ACTIVE) {
            active++;
        } else if (bookings[i].status == BOOKING_CANCELLED) {
            cancelled++;
        } else if (bookings[i].status == BOOKING_CHECKED_IN) {
            checked_in++;
        } else if (bookings[i].status == BOOKING_COMPLETED) {
            completed++;
        }

        if (bookings[i].status != BOOKING_CANCELLED) {
            non_cancelled++;
            if (parse_date(bookings[i].check_in, &y1, &m1, &d1) &&
                parse_date(bookings[i].check_out, &y2, &m2, &d2)) {
                nights = days_between(y1, m1, d1, y2, m2, d2);
                if (nights > 0) {
                    total_nights += (long)nights;
                }
            }
        }
    }

    if (total > 0) {
        cancel_rate = (cancelled * 100) / total;
    }

    if (non_cancelled > 0) {
        avg_stay = (int)((total_nights * 2 + non_cancelled) / (2 * non_cancelled));
    }

    printf("\n----- Booking Statistics -----\n");
    printf("Total bookings:    %d\n", total);
    printf("Active:            %d\n", active);
    printf("Cancelled:         %d\n", cancelled);
    printf("Checked-in:        %d\n", checked_in);
    printf("Completed:         %d\n", completed);
    if (total > 0) {
        printf("Cancellation rate: %d%%\n", cancel_rate);
    } else {
        printf("Cancellation rate: n/a\n");
    }
    if (non_cancelled > 0) {
        printf("Average stay:      %d night(s)\n", avg_stay);
    } else {
        printf("Average stay:      n/a\n");
    }
}

/*
 * RoomStat - Aggregated performance for a single room (local to this module).
 */
typedef struct {
    int room_number;
    int booking_count;
    long total_nights;
} RoomStat;

/*
 * report_room_performance - Per-room bookings and nights, sorted by nights.
 *
 * Logic:
 *   1. Load rooms and bookings. Refuse if either load fails.
 *   2. Build one stat row per room (room number, 0 bookings, 0 nights).
 *   3. For each non-cancelled booking, add 1 booking and its nights to the
 *      matching room's row.
 *   4. Sort rows by total_nights descending using hand-written selection sort.
 *   5. Print room, bookings, total nights for each row.
 */
static void report_room_performance(void) {
    Room rooms[MAX_ROOMS];
    int room_count = 0;
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    RoomStat stats[MAX_ROOMS];
    int stat_count = 0;
    int i;
    int j;
    int k;

    if (!load_rooms(rooms, &room_count)) {
        printf("Report refused: room data could not be loaded.\n");
        return;
    }
    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Report refused: booking data could not be loaded.\n");
        return;
    }

    for (i = 0; i < room_count; i++) {
        stats[stat_count].room_number = rooms[i].room_number;
        stats[stat_count].booking_count = 0;
        stats[stat_count].total_nights = 0;
        stat_count++;
    }

    for (i = 0; i < booking_count; i++) {
        int y1, m1, d1;
        int y2, m2, d2;
        int nights;

        if (bookings[i].status == BOOKING_CANCELLED) {
            continue;
        }
        for (j = 0; j < stat_count; j++) {
            if (stats[j].room_number == bookings[i].room_number) {
                stats[j].booking_count++;
                if (parse_date(bookings[i].check_in, &y1, &m1, &d1) &&
                    parse_date(bookings[i].check_out, &y2, &m2, &d2)) {
                    nights = days_between(y1, m1, d1, y2, m2, d2);
                    if (nights > 0) {
                        stats[j].total_nights += (long)nights;
                    }
                }
                break;
            }
        }
    }

    /* Selection sort by total_nights descending (hand-written). */
    for (i = 0; i < stat_count - 1; i++) {
        int best = i;

        for (j = i + 1; j < stat_count; j++) {
            if (stats[j].total_nights > stats[best].total_nights ||
                (stats[j].total_nights == stats[best].total_nights &&
                 stats[j].room_number < stats[best].room_number)) {
                best = j;
            }
        }
        if (best != i) {
            RoomStat tmp = stats[i];
            stats[i] = stats[best];
            stats[best] = tmp;
        }
    }

    printf("\n----- Room Performance -----\n");
    printf("%-8.8s %-12s %-12s\n", "Room", "Bookings", "Total Nights");
    printf("--------------------------------\n");
    for (k = 0; k < stat_count; k++) {
        printf("%-8d %-12d %-12ld\n",
               stats[k].room_number,
               stats[k].booking_count,
               stats[k].total_nights);
    }
}
