#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include "hotel.h"

/*
 * billing.c - Module 9: Billing and Payments (admin only)
 *
 * Purpose:
 *   Lets an authenticated admin view bills, record payments, view payment
 *   history, list unpaid bills, and generate missing bills for completed
 *   bookings. Bills are created automatically when a guest checks out.
 *
 * Money rules:
 *   - Everything is int cents. No double, no float anywhere.
 *   - TAX_PERCENT = 10. tax = (subtotal * TAX_PERCENT + 50) / 100 computed
 *     with long (half-up rounding), then checked to fit in int.
 *   - Nightly rate = booking.total_cents / nights. Uses the booking's saved
 *     price, not the room's current price, so later price edits never
 *     change old bills.
 *   - Extra nights (late check-out) = days_between(planned check_out,
 *     actual departure) if positive, else 0. Charged at the same nightly
 *     rate. Early check-out gives no refund. Cap extra nights at 30.
 *   - subtotal = booking.total_cents + extra_nights * rate; tax; total =
 *     subtotal + tax. Overflow check with long.
 *
 * Quality rules:
 *   - fgets/strtol only, no scanf, no atoi
 *   - Prototypes in include/hotel.h
 *   - #include "hotel.h"
 *   - No globals
 *   - Static helpers
 *   - load returns 0 on corruption; callers refuse to save
 *   - Safe tmp+bak save with recovery (no system() calls)
 *   - read_int prints the prompt (no extra printf before it)
 *   - One statement per line
 */

/* Forward declarations (internal to this module) */
static void display_billing_menu(void);
static void view_bill(void);
static void record_payment(void);
static void payment_history(void);
static void unpaid_bills(void);
static void generate_missing_bill(void);

/*
 * billing_module - Entry point for the Billing and Payments module.
 *
 * Called from admin_dashboard() after successful admin_login().
 * Does not call admin_login() itself.
 */
void billing_module(void) {
    int choice;
    int running = 1;

    while (running) {
        display_billing_menu();

        if (read_int("Enter your choice: ", 1, 6, &choice) == 0) {
            printf("Input stream closed. Returning to admin panel...\n");
            running = 0;
            continue;
        }

        switch (choice) {
            case 1:
                view_bill();
                break;
            case 2:
                record_payment();
                break;
            case 3:
                payment_history();
                break;
            case 4:
                unpaid_bills();
                break;
            case 5:
                generate_missing_bill();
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
 * display_billing_menu - Prints the billing submenu options.
 */
static void display_billing_menu(void) {
    printf("\n---------- BILLING AND PAYMENTS ----------\n");
    printf("1. View bill for a booking\n");
    printf("2. Record a payment\n");
    printf("3. Payment history for a booking\n");
    printf("4. Unpaid bills\n");
    printf("5. Generate missing bill\n");
    printf("6. Back to admin panel\n");
    printf("------------------------------------------\n");
}

/*
 * load_bills - Reads all bill records from BILLS_FILE into an array.
 *
 * Returns 1 on success, 0 if the file could not be opened (other than
 * ENOENT) or if a corrupted line is found. ENOENT means no bills yet
 * (count = 0, return 1).
 */
int load_bills(Bill *list, int max, int *count) {
    FILE *file;
    char line[LINE_SIZE];
    int n = 0;
    int corrupted = 0;
    int y, m, d;
    int line_no = 0;

    *count = 0;

    file = fopen(BILLS_FILE, "r");
    if (file == NULL) {
        if (errno == ENOENT) {
            FILE *bak = fopen("data/bills.bak", "r");
            if (bak != NULL) {
                fclose(bak);
                if (rename("data/bills.bak", BILLS_FILE) == 0) {
                    printf("Recovered bills.txt from backup.\n");
                    file = fopen(BILLS_FILE, "r");
                    if (file == NULL) {
                        perror(BILLS_FILE);
                        return 0;
                    }
                } else {
                    perror("Error restoring bills.txt from backup");
                    return 0;
                }
            } else {
                return 1;
            }
        } else {
            perror(BILLS_FILE);
            return 0;
        }
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        line_no++;
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] == '\n') {
            line[len - 1] = '\0';
            len--;
        }
        if (len > 0 && line[len - 1] == '\r') {
            line[len - 1] = '\0';
        }
        if (line[0] == '\0') {
            continue;
        }

        if (n >= max) {
            fprintf(stderr, "Warning: more than %d bill records in file. Extra records ignored.\n", max);
            corrupted = 1;
            continue;
        }

        int fields = sscanf(line, "%d|%19[^|]|%d|%d|%d|%d|%d|%d|%d|%10[^\n]",
                            &list[n].booking_id, list[n].customer_id,
                            &list[n].room_number, &list[n].nights,
                            &list[n].rate_cents, &list[n].extra_nights,
                            &list[n].subtotal_cents, &list[n].tax_cents,
                            &list[n].total_cents, list[n].departure);

        if (fields < 10) {
            fprintf(stderr, "Warning: corrupted record at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        if (!parse_date(list[n].departure, &y, &m, &d)) {
            fprintf(stderr, "Warning: bad departure date at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        if (list[n].total_cents != list[n].subtotal_cents + list[n].tax_cents) {
            fprintf(stderr, "Warning: bill total != subtotal + tax at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        if (list[n].nights < 0 || list[n].rate_cents < 0 || list[n].extra_nights < 0 ||
            list[n].subtotal_cents < 0 || list[n].tax_cents < 0 || list[n].total_cents < 0) {
            fprintf(stderr, "Warning: negative value at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        n++;
    }

    if (fclose(file) != 0) {
        perror("Error closing bill file");
        return 0;
    }

    if (corrupted) {
        *count = n;
        return 0;
    }

    *count = n;
    return 1;
}

/*
 * save_bills_all - Writes all bill records crash-safely.
 *
 * Same safe temp-file plus rename pattern as save_bookings_all.
 */
int save_bills_all(const Bill *list, int count) {
    FILE *tmp = NULL;

    if (remove("data/bills.bak") != 0) {
        if (errno != ENOENT) {
            perror("Error removing stale bills.bak");
            return 0;
        }
    }

    tmp = fopen(BILLS_TMP_FILE, "w");
    if (tmp == NULL) {
        perror("Error opening temp bill file");
        return 0;
    }

    for (int i = 0; i < count; i++) {
        int result = fprintf(tmp, "%d|%s|%d|%d|%d|%d|%d|%d|%d|%s\n",
                             list[i].booking_id, list[i].customer_id,
                             list[i].room_number, list[i].nights,
                             list[i].rate_cents, list[i].extra_nights,
                             list[i].subtotal_cents, list[i].tax_cents,
                             list[i].total_cents, list[i].departure);
        if (result < 0) {
            perror("Error writing to temp bill file");
            fclose(tmp);
            remove(BILLS_TMP_FILE);
            return 0;
        }
    }

    if (fclose(tmp) != 0) {
        perror("Error closing temp bill file");
        remove(BILLS_TMP_FILE);
        return 0;
    }
    tmp = NULL;

    if (rename(BILLS_TMP_FILE, BILLS_FILE) != 0) {
        if (rename(BILLS_FILE, "data/bills.bak") != 0) {
            perror("Error moving bills.txt to bills.bak");
            remove(BILLS_TMP_FILE);
            return 0;
        }

        if (rename(BILLS_TMP_FILE, BILLS_FILE) != 0) {
            perror("Error renaming temp bill file to bills.txt");

            if (rename("data/bills.bak", BILLS_FILE) != 0) {
                perror("Error restoring bills.txt from bills.bak");
            }
            remove(BILLS_TMP_FILE);
            return 0;
        }

        remove("data/bills.bak");
    }

    return 1;
}

/*
 * find_bill - Finds the index of a bill by booking_id.
 *
 * Returns index, or -1 if not found.
 */
int find_bill(const Bill *list, int count, int booking_id) {
    for (int i = 0; i < count; i++) {
        if (list[i].booking_id == booking_id) {
            return i;
        }
    }
    return -1;
}

/*
 * load_payments - Reads all payment records from PAYMENTS_FILE into an array.
 *
 * Returns 1 on success, 0 if the file could not be opened (other than
 * ENOENT) or if a corrupted line is found. ENOENT means no payments yet.
 */
int load_payments(Payment *list, int max, int *count) {
    FILE *file;
    char line[LINE_SIZE];
    int n = 0;
    int corrupted = 0;
    int y, m, d;
    int line_no = 0;

    *count = 0;

    file = fopen(PAYMENTS_FILE, "r");
    if (file == NULL) {
        if (errno == ENOENT) {
            FILE *bak = fopen("data/payments.bak", "r");
            if (bak != NULL) {
                fclose(bak);
                if (rename("data/payments.bak", PAYMENTS_FILE) == 0) {
                    printf("Recovered payments.txt from backup.\n");
                    file = fopen(PAYMENTS_FILE, "r");
                    if (file == NULL) {
                        perror(PAYMENTS_FILE);
                        return 0;
                    }
                } else {
                    perror("Error restoring payments.txt from backup");
                    return 0;
                }
            } else {
                return 1;
            }
        } else {
            perror(PAYMENTS_FILE);
            return 0;
        }
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        line_no++;
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] == '\n') {
            line[len - 1] = '\0';
            len--;
        }
        if (len > 0 && line[len - 1] == '\r') {
            line[len - 1] = '\0';
        }
        if (line[0] == '\0') {
            continue;
        }

        if (n >= max) {
            fprintf(stderr, "Warning: more than %d payment records in file. Extra records ignored.\n", max);
            corrupted = 1;
            continue;
        }

        int fields = sscanf(line, "%d|%d|%d|%d|%10[^\n]",
                            &list[n].payment_id, &list[n].booking_id,
                            &list[n].amount_cents, &list[n].method,
                            list[n].date);

        if (fields < 5) {
            fprintf(stderr, "Warning: corrupted record at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        if (!parse_date(list[n].date, &y, &m, &d)) {
            fprintf(stderr, "Warning: bad payment date at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        if (list[n].method != PAY_CASH && list[n].method != PAY_CARD && list[n].method != PAY_ONLINE) {
            fprintf(stderr, "Warning: unknown payment method at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        if (list[n].amount_cents <= 0 || list[n].payment_id < 0 || list[n].booking_id < 0) {
            fprintf(stderr, "Warning: invalid amount or ids at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        n++;
    }

    if (fclose(file) != 0) {
        perror("Error closing payment file");
        return 0;
    }

    if (corrupted) {
        *count = n;
        return 0;
    }

    *count = n;
    return 1;
}

/*
 * save_payments_all - Writes all payment records crash-safely.
 */
int save_payments_all(const Payment *list, int count) {
    FILE *tmp = NULL;

    if (remove("data/payments.bak") != 0) {
        if (errno != ENOENT) {
            perror("Error removing stale payments.bak");
            return 0;
        }
    }

    tmp = fopen(PAYMENTS_TMP_FILE, "w");
    if (tmp == NULL) {
        perror("Error opening temp payment file");
        return 0;
    }

    for (int i = 0; i < count; i++) {
        int result = fprintf(tmp, "%d|%d|%d|%d|%s\n",
                             list[i].payment_id, list[i].booking_id,
                             list[i].amount_cents, list[i].method,
                             list[i].date);
        if (result < 0) {
            perror("Error writing to temp payment file");
            fclose(tmp);
            remove(PAYMENTS_TMP_FILE);
            return 0;
        }
    }

    if (fclose(tmp) != 0) {
        perror("Error closing temp payment file");
        remove(PAYMENTS_TMP_FILE);
        return 0;
    }
    tmp = NULL;

    if (rename(PAYMENTS_TMP_FILE, PAYMENTS_FILE) != 0) {
        if (rename(PAYMENTS_FILE, "data/payments.bak") != 0) {
            perror("Error moving payments.txt to payments.bak");
            remove(PAYMENTS_TMP_FILE);
            return 0;
        }

        if (rename(PAYMENTS_TMP_FILE, PAYMENTS_FILE) != 0) {
            perror("Error renaming temp payment file to payments.txt");

            if (rename("data/payments.bak", PAYMENTS_FILE) != 0) {
                perror("Error restoring payments.txt from payments.bak");
            }
            remove(PAYMENTS_TMP_FILE);
            return 0;
        }

        remove("data/payments.bak");
    }

    return 1;
}

/*
 * amount_paid - Returns total amount paid for a booking (long sum, capped).
 */
int amount_paid(const Payment *list, int count, int booking_id) {
    long total = 0;
    for (int i = 0; i < count; i++) {
        if (list[i].booking_id == booking_id) {
            total += list[i].amount_cents;
            if (total > 2147483647L) {
                total = 2147483647L;
            }
        }
    }
    return (int)total;
}

/*
 * payment_method_text - Converts a payment method code to text.
 */
const char *payment_method_text(int method) {
    switch (method) {
        case PAY_CASH:    return "Cash";
        case PAY_CARD:    return "Card";
        case PAY_ONLINE:  return "Online";
        default:          return "Unknown";
    }
}

/*
 * parse_money - Parses a money string into cents.
 *
 * Accepts only digits with an optional "." and 1 or 2 decimals:
 *   "100", "100.5", "100.50"
 * Rejects: negative, "10.123", empty, letters, more than 7 digits before
 * the dot. Zero is accepted here and rejected by the caller.
 *
 * No double or float is used: the integer part and fractional part are
 * parsed digit by digit, then combined as dollars * 100 + cents_part.
 *
 * Returns 1 on success (cents filled), 0 on failure.
 */
int parse_money(const char *s, int *cents) {
    int len;
    int i;
    int dot_pos;
    int digits_after_dot;
    int before_len;
    long dollars;
    long cents_part;
    long total_cents;

    if (s == NULL || cents == NULL) {
        return 0;
    }

    len = (int)strlen(s);
    if (len == 0) {
        return 0;
    }

    dot_pos = -1;
    for (i = 0; i < len; i++) {
        if (s[i] == '.') {
            if (dot_pos != -1) {
                return 0;
            }
            dot_pos = i;
        } else if (s[i] < '0' || s[i] > '9') {
            return 0;
        }
    }

    before_len = (dot_pos == -1) ? len : dot_pos;
    if (before_len == 0 || before_len > 7) {
        return 0;
    }

    digits_after_dot = (dot_pos == -1) ? 0 : (len - dot_pos - 1);
    if (digits_after_dot > 2) {
        return 0;
    }
    if (dot_pos != -1 && digits_after_dot == 0) {
        return 0;
    }

    dollars = 0;
    for (i = 0; i < before_len; i++) {
        dollars = dollars * 10 + (s[i] - '0');
        if (dollars > 214748364L) {
            return 0;
        }
    }

    cents_part = 0;
    if (digits_after_dot == 1) {
        cents_part = (s[dot_pos + 1] - '0') * 10;
    } else if (digits_after_dot == 2) {
        cents_part = (s[dot_pos + 1] - '0') * 10 + (s[dot_pos + 2] - '0');
    }

    total_cents = dollars * 100 + cents_part;
    if (total_cents > 2147483647L) {
        return 0;
    }

    *cents = (int)total_cents;
    return 1;
}

/*
 * format_money - Formats cents as $DOLLARS.CC into out.
 */
void format_money(char *out, size_t size, long cents) {
    long dollars = cents / 100;
    long c = cents % 100;
    if (c < 0) {
        c = -c;
    }
    snprintf(out, size, "$%ld.%02ld", dollars, c);
}

/*
 * find_customer_name - Looks up a customer name by ID into an output buffer.
 * Returns 1 on success, 0 if not found or customers fail to load.
 */
int find_customer_name(const char *customer_id, char *name_out, size_t size) {
    Customer customers[MAX_CUSTOMERS];
    int customer_count = 0;
    int index;

    if (!load_customers(customers, &customer_count)) {
        return 0;
    }

    index = find_customer(customers, customer_count, customer_id);
    if (index == -1) {
        return 0;
    }

    strncpy(name_out, customers[index].name, size - 1);
    name_out[size - 1] = '\0';
    return 1;
}

/*
 * view_bill - Shows an itemised bill for a booking.
 */
static void view_bill(void) {
    Bill bills[MAX_BILLS];
    int bill_count = 0;
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    Payment payments[MAX_PAYMENTS];
    int payment_count = 0;
    int booking_id;
    int index;
    int paid;
    long balance_long;
    char money_buf[32];
    char guest_name[NAME_SIZE];

    if (!load_bills(bills, MAX_BILLS, &bill_count)) {
        printf("Bill file is damaged. Please contact the administrator.\n");
        return;
    }

    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }

    if (!load_payments(payments, MAX_PAYMENTS, &payment_count)) {
        printf("Payment file is damaged. Please contact the administrator.\n");
        return;
    }

    if (read_int("Enter booking ID: ", 1, 999999, &booking_id) == 0) {
        printf("Input stream closed.\n");
        return;
    }

    index = find_bill(bills, bill_count, booking_id);
    if (index == -1) {
        printf("No bill for this booking.\n");
        return;
    }

    if (!find_customer_name(bills[index].customer_id, guest_name, sizeof(guest_name))) {
        snprintf(guest_name, sizeof(guest_name), "Unknown");
    }
    paid = amount_paid(payments, payment_count, booking_id);
    balance_long = (long)bills[index].total_cents - paid;
    if (balance_long < 0) {
        balance_long = 0;
    }

    printf("\n----- Bill for Booking %d -----\n", booking_id);
    printf("Guest:      %s\n", guest_name);
    printf("Room:       %d\n", bills[index].room_number);
    printf("Nights:     %d\n", bills[index].nights);
    format_money(money_buf, sizeof(money_buf), bills[index].rate_cents);
    printf("Rate:       %s/night\n", money_buf);
    printf("Room %d nights x %s = ", bills[index].nights, money_buf);
    format_money(money_buf, sizeof(money_buf), (long)bills[index].nights * bills[index].rate_cents);
    printf("%s\n", money_buf);
    if (bills[index].extra_nights > 0) {
        format_money(money_buf, sizeof(money_buf), bills[index].rate_cents);
        printf("Extra %d nights x %s = ", bills[index].extra_nights, money_buf);
        format_money(money_buf, sizeof(money_buf), (long)bills[index].extra_nights * bills[index].rate_cents);
        printf("%s\n", money_buf);
    }
    format_money(money_buf, sizeof(money_buf), bills[index].subtotal_cents);
    printf("Subtotal:   %s\n", money_buf);
    format_money(money_buf, sizeof(money_buf), bills[index].tax_cents);
    printf("Tax:        %s\n", money_buf);
    format_money(money_buf, sizeof(money_buf), bills[index].total_cents);
    printf("Total:      %s\n", money_buf);
    format_money(money_buf, sizeof(money_buf), paid);
    printf("Paid:       %s\n", money_buf);
    format_money(money_buf, sizeof(money_buf), balance_long);
    printf("Balance:    %s\n", money_buf);

    if (balance_long == 0) {
        printf("Status:     Paid\n");
    } else if (paid > 0) {
        printf("Status:     Partial\n");
    } else {
        printf("Status:     Unpaid\n");
    }
}

/*
 * record_payment - Records a payment for a booking.
 */
static void record_payment(void) {
    Bill bills[MAX_BILLS];
    int bill_count = 0;
    Payment payments[MAX_PAYMENTS];
    int payment_count = 0;
    int booking_id;
    int index;
    int balance;
    int amount_cents;
    int method;
    int new_payment_id;
    char date_buf[11];
    char amount_input[LINE_SIZE];
    char confirm[8];
    int rl;
    int i;
    char money_buf[32];
    char guest_name[NAME_SIZE];

    if (payment_count >= MAX_PAYMENTS) {
        printf("Payment list is full.\n");
        return;
    }

    if (!load_bills(bills, MAX_BILLS, &bill_count)) {
        printf("Bill file is damaged. Please contact the administrator.\n");
        return;
    }

    if (!load_payments(payments, MAX_PAYMENTS, &payment_count)) {
        printf("Payment file is damaged. Please contact the administrator.\n");
        return;
    }

    if (payment_count >= MAX_PAYMENTS) {
        printf("Payment list is full.\n");
        return;
    }

    if (read_int("Enter booking ID: ", 1, 999999, &booking_id) == 0) {
        printf("Input stream closed.\n");
        return;
    }

    index = find_bill(bills, bill_count, booking_id);
    if (index == -1) {
        printf("No bill for this booking.\n");
        return;
    }

    balance = bills[index].total_cents - amount_paid(payments, payment_count, booking_id);
    if (balance <= 0) {
        printf("This bill is already paid in full.\n");
        return;
    }

    format_money(money_buf, sizeof(money_buf), balance);
    printf("Balance: %s\n", money_buf);

    printf("Enter amount: ");
    rl = read_line(amount_input, sizeof(amount_input));
    if (rl == 0) {
        printf("Input stream closed.\n");
        return;
    }
    if (rl == -1) {
        printf("Input too long.\n");
        return;
    }
    if (strlen(amount_input) == 0) {
        printf("Amount is required.\n");
        return;
    }
    if (!parse_money(amount_input, &amount_cents)) {
        printf("Invalid amount.\n");
        return;
    }
    if (amount_cents == 0) {
        printf("Amount must be greater than zero.\n");
        return;
    }
    if (amount_cents > balance) {
        format_money(money_buf, sizeof(money_buf), balance);
        printf("Amount exceeds the balance of %s.\n", money_buf);
        return;
    }

    if (read_int("Method (1=Cash, 2=Card, 3=Online): ", 1, 3, &method) == 0) {
        printf("Input stream closed.\n");
        return;
    }

    today_date(date_buf, sizeof(date_buf));

    new_payment_id = 1;
    for (i = 0; i < payment_count; i++) {
        if (payments[i].payment_id >= new_payment_id) {
            new_payment_id = payments[i].payment_id + 1;
        }
    }

    if (!find_customer_name(bills[index].customer_id, guest_name, sizeof(guest_name))) {
        snprintf(guest_name, sizeof(guest_name), "Unknown");
    }
    format_money(money_buf, sizeof(money_buf), amount_cents);

    printf("\n----- Receipt -----\n");
    printf("Booking:    %d\n", booking_id);
    printf("Guest:      %s\n", guest_name);
    printf("Amount:     %s\n", money_buf);
    printf("Method:     %s\n", payment_method_text(method));
    printf("Date:       %s\n", date_buf);

    printf("Type YES to confirm: ");
    rl = read_line(confirm, sizeof(confirm));
    if (rl == 0) {
        printf("Input stream closed.\n");
        return;
    }
    if (rl == -1) {
        printf("Input too long.\n");
        return;
    }
    if (strcmp(confirm, "YES") != 0) {
        printf("Payment cancelled.\n");
        return;
    }

    if (payment_count >= MAX_PAYMENTS) {
        printf("Payment list is full.\n");
        return;
    }

    payments[payment_count].payment_id = new_payment_id;
    payments[payment_count].booking_id = booking_id;
    payments[payment_count].amount_cents = amount_cents;
    payments[payment_count].method = method;
    strncpy(payments[payment_count].date, date_buf, 10);
    payments[payment_count].date[10] = '\0';
    payment_count++;

    if (!save_payments_all(payments, payment_count)) {
        printf("Failed to save payment.\n");
        return;
    }

    printf("Payment recorded.\n");
}

/*
 * payment_history - Shows all payments for a booking.
 */
static void payment_history(void) {
    Payment payments[MAX_PAYMENTS];
    int payment_count = 0;
    Bill bills[MAX_BILLS];
    int bill_count = 0;
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    Customer customers[MAX_CUSTOMERS];
    int customer_count = 0;
    int booking_id;
    int i;
    int found = 0;
    long total_paid = 0;
    char money_buf[32];

    if (!load_payments(payments, MAX_PAYMENTS, &payment_count)) {
        printf("Payment file is damaged. Please contact the administrator.\n");
        return;
    }

    if (!load_bills(bills, MAX_BILLS, &bill_count)) {
        printf("Bill file is damaged. Please contact the administrator.\n");
        return;
    }

    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }

    if (!load_customers(customers, &customer_count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return;
    }

    if (read_int("Enter booking ID: ", 1, 999999, &booking_id) == 0) {
        printf("Input stream closed.\n");
        return;
    }

    /* Verify the booking exists (in bookings or bills). */
    int booking_found = 0;
    for (i = 0; i < booking_count; i++) {
        if (bookings[i].booking_id == booking_id) {
            booking_found = 1;
            break;
        }
    }
    if (!booking_found && find_bill(bills, bill_count, booking_id) == -1) {
        printf("Booking not found.\n");
        return;
    }

    char history_guest[NAME_SIZE];
    snprintf(history_guest, sizeof(history_guest), "Unknown");
    int bill_index = find_bill(bills, bill_count, booking_id);
    if (bill_index != -1) {
        if (!find_customer_name(bills[bill_index].customer_id, history_guest, sizeof(history_guest))) {
            snprintf(history_guest, sizeof(history_guest), "Unknown");
        }
    } else {
        for (i = 0; i < booking_count; i++) {
            if (bookings[i].booking_id == booking_id) {
                if (!find_customer_name(bookings[i].customer_id, history_guest, sizeof(history_guest))) {
                    snprintf(history_guest, sizeof(history_guest), "Unknown");
                }
                break;
            }
        }
    }

    printf("\n----- Payment History for Booking %d -----\n", booking_id);
    printf("Guest: %s\n", history_guest);
    printf("%-10.10s %-10.10s %-12s %-10s %-12s\n", "Payment ID", "Booking ID", "Amount", "Method", "Date");
    printf("----------------------------------------------------------------\n");

    for (i = 0; i < payment_count; i++) {
        if (payments[i].booking_id == booking_id) {
            char id_buf[16];
            char bid_buf[16];
            snprintf(id_buf, sizeof(id_buf), "%d", payments[i].payment_id);
            snprintf(bid_buf, sizeof(bid_buf), "%d", payments[i].booking_id);
            format_money(money_buf, sizeof(money_buf), payments[i].amount_cents);
            printf("%-10.10s %-10.10s %-12s %-10s %-12s\n",
                   id_buf, bid_buf, money_buf,
                   payment_method_text(payments[i].method), payments[i].date);
            total_paid += payments[i].amount_cents;
            found = 1;
        }
    }

    if (!found) {
        printf("No payments for this booking.\n");
    } else {
        format_money(money_buf, sizeof(money_buf), total_paid);
        printf("------------------------------------------------------------\n");
        printf("Total paid: %s\n", money_buf);
    }
}

/*
 * unpaid_bills - Lists bills with a balance due, plus completed bookings
 * with no bill marked "no bill".
 */
static void unpaid_bills(void) {
    Bill bills[MAX_BILLS];
    int bill_count = 0;
    Payment payments[MAX_PAYMENTS];
    int payment_count = 0;
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    Customer customers[MAX_CUSTOMERS];
    int customer_count = 0;
    int i;
    int found = 0;
    char money_buf[32];
    char id_buf[16];
    char bid_buf[16];
    int *billed = NULL;


    if (!load_bills(bills, MAX_BILLS, &bill_count)) {
        printf("Bill file is damaged. Please contact the administrator.\n");
        return;
    }

    if (!load_payments(payments, MAX_PAYMENTS, &payment_count)) {
        printf("Payment file is damaged. Please contact the administrator.\n");
        return;
    }

    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }

    if (!load_customers(customers, &customer_count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return;
    }

    billed = (int *)calloc((size_t)booking_count, sizeof(int));
    if (billed == NULL) {
        printf("Memory allocation failed.\n");
        return;
    }

    for (i = 0; i < bill_count; i++) {
        int j;
        for (j = 0; j < booking_count; j++) {
            if (bookings[j].booking_id == bills[i].booking_id) {
                billed[j] = 1;
                break;
            }
        }
    }

    printf("\n----- Unpaid Bills -----\n");
    printf("%-8.8s %-20.20s %-12s %-10s %-10s %-10s\n", "Booking", "Guest Name", "Total", "Paid", "Balance", "Status");
    printf("--------------------------------------------------------------------------------\n");

    for (i = 0; i < bill_count; i++) {
        int j;
        int paid;
        long balance_long;
        char bill_guest[NAME_SIZE];

        for (j = 0; j < booking_count; j++) {
            if (bookings[j].booking_id == bills[i].booking_id) {
                break;
            }
        }
        if (j == booking_count) {
            continue;
        }

        if (!find_customer_name(bills[i].customer_id, bill_guest, sizeof(bill_guest))) {
            snprintf(bill_guest, sizeof(bill_guest), "Unknown");
        }
        paid = amount_paid(payments, payment_count, bills[i].booking_id);
        balance_long = (long)bills[i].total_cents - paid;
        if (balance_long < 0) {
            balance_long = 0;
        }
        if (balance_long == 0) {
            continue;
        }

        snprintf(id_buf, sizeof(id_buf), "%d", bills[i].booking_id);
        format_money(money_buf, sizeof(money_buf), bills[i].total_cents);
        printf("%-8.8s %-20.20s %-12s ", id_buf, bill_guest, money_buf);
        format_money(money_buf, sizeof(money_buf), paid);
        printf("%-10s ", money_buf);
        format_money(money_buf, sizeof(money_buf), balance_long);
        printf("%-10s ", money_buf);
        if (paid > 0) {
            printf("Partial\n");
        } else {
            printf("Unpaid\n");
        }
        found = 1;
    }

    /* Completed bookings with no bill */
    for (i = 0; i < booking_count; i++) {
        char booking_guest[NAME_SIZE];
        if (bookings[i].status != BOOKING_COMPLETED || billed[i] != 0) {
            continue;
        }
        if (!find_customer_name(bookings[i].customer_id, booking_guest, sizeof(booking_guest))) {
            snprintf(booking_guest, sizeof(booking_guest), "Unknown");
        }
        snprintf(bid_buf, sizeof(bid_buf), "%d", bookings[i].booking_id);
        printf("%-8.8s %-20.20s %-12s %-10s %-10s %-10s\n",
               bid_buf, booking_guest, "-", "-", "-", "no bill");
        found = 1;
    }

    free(billed);

    if (!found) {
        printf("No unpaid bills.\n");
    }
}

/*
 * generate_missing_bill - Generates a bill for a completed booking without one.
 */
static void generate_missing_bill(void) {
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    Bill bills[MAX_BILLS];
    int bill_count = 0;
    Customer customers[MAX_CUSTOMERS];
    int customer_count = 0;
    int i;
    int candidate_count = 0;
    int candidate_indices[MAX_BOOKINGS];
    int booking_id;
    int index;
    int nights;
    int rate_cents;
    char departure[11];
    int d_y, d_m, d_d;
    int ci_y, ci_m, ci_d;
    int co_y, co_m, co_d;
    int extra_nights;
    long subtotal_long;
    long tax_long;
    long total_long;
    char money_buf[32];

    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }

    if (!load_bills(bills, MAX_BILLS, &bill_count)) {
        printf("Bill file is damaged. Please contact the administrator.\n");
        return;
    }

    if (!load_customers(customers, &customer_count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return;
    }

    for (i = 0; i < booking_count; i++) {
        int already = 0;
        int j;
        if (bookings[i].status != BOOKING_COMPLETED) {
            continue;
        }
        for (j = 0; j < bill_count; j++) {
            if (bills[j].booking_id == bookings[i].booking_id) {
                already = 1;
                break;
            }
        }
        if (!already) {
            candidate_indices[candidate_count] = i;
            candidate_count++;
        }
    }

    if (candidate_count == 0) {
        printf("No completed bookings without a bill.\n");
        return;
    }

    printf("\n----- Completed bookings without a bill -----\n");
    printf("%-8.8s %-20.20s %-12s %-12s %-12s\n", "Booking", "Guest Name", "Check-in", "Check-out", "Total");
    printf("--------------------------------------------------------------------------------\n");

    for (i = 0; i < candidate_count; i++) {
        int bidx = candidate_indices[i];
        char cand_guest[NAME_SIZE];
        if (!find_customer_name(bookings[bidx].customer_id, cand_guest, sizeof(cand_guest))) {
            snprintf(cand_guest, sizeof(cand_guest), "Unknown");
        }
        char id_buf[16];
        snprintf(id_buf, sizeof(id_buf), "%d", bookings[bidx].booking_id);
        format_money(money_buf, sizeof(money_buf), bookings[bidx].total_cents);
        printf("%-8.8s %-20.20s %-12s %-12s %-12s\n",
               id_buf, cand_guest, bookings[bidx].check_in, bookings[bidx].check_out, money_buf);
    }

    if (read_int("Enter booking ID to bill: ", 1, 999999, &booking_id) == 0) {
        printf("Input stream closed.\n");
        return;
    }

    index = -1;
    for (i = 0; i < candidate_count; i++) {
        if (bookings[candidate_indices[i]].booking_id == booking_id) {
            index = candidate_indices[i];
            break;
        }
    }
    if (index == -1) {
        printf("Booking not found or already has a bill.\n");
        return;
    }

    printf("Enter actual departure date (YYYY-MM-DD): ");
    {
        char dep_input[LINE_SIZE];
        if (read_line(dep_input, sizeof(dep_input)) == 0) {
            printf("Input stream closed.\n");
            return;
        }
        if (strlen(dep_input) != 10 || !parse_date(dep_input, &d_y, &d_m, &d_d)) {
            printf("Invalid departure date.\n");
            return;
        }
        strncpy(departure, dep_input, 10);
        departure[10] = '\0';
    }

    parse_date(bookings[index].check_in, &ci_y, &ci_m, &ci_d);
    parse_date(bookings[index].check_out, &co_y, &co_m, &co_d);

    if (days_between(ci_y, ci_m, ci_d, d_y, d_m, d_d) < 0) {
        printf("Departure date must be on or after the check-in date.\n");
        return;
    }

    nights = days_between(ci_y, ci_m, ci_d, co_y, co_m, co_d);
    rate_cents = bookings[index].total_cents / nights;
    extra_nights = days_between(co_y, co_m, co_d, d_y, d_m, d_d);
    if (extra_nights < 0) {
        extra_nights = 0;
    }
    if (extra_nights > MAX_STAY_NIGHTS) {
        extra_nights = MAX_STAY_NIGHTS;
    }

    subtotal_long = (long)bookings[index].total_cents + (long)extra_nights * rate_cents;
    tax_long = (subtotal_long * TAX_PERCENT + 50) / 100;
    total_long = subtotal_long + tax_long;

    if (subtotal_long > 2147483647L || tax_long > 2147483647L || total_long > 2147483647L) {
        printf("Bill overflow.\n");
        return;
    }

    if (bill_count >= MAX_BILLS) {
        printf("Bill list is full.\n");
        return;
    }

    bills[bill_count].booking_id = bookings[index].booking_id;
    strncpy(bills[bill_count].customer_id, bookings[index].customer_id, ID_SIZE - 1);
    bills[bill_count].customer_id[ID_SIZE - 1] = '\0';
    bills[bill_count].room_number = bookings[index].room_number;
    bills[bill_count].nights = nights;
    bills[bill_count].rate_cents = rate_cents;
    bills[bill_count].extra_nights = extra_nights;
    bills[bill_count].subtotal_cents = (int)subtotal_long;
    bills[bill_count].tax_cents = (int)tax_long;
    bills[bill_count].total_cents = (int)total_long;
    strncpy(bills[bill_count].departure, departure, 10);
    bills[bill_count].departure[10] = '\0';
    bill_count++;

    if (!save_bills_all(bills, bill_count)) {
        printf("Failed to save bill.\n");
        return;
    }

    format_money(money_buf, sizeof(money_buf), total_long);
    printf("Bill generated for booking %d. Total: %s\n", booking_id, money_buf);
}
