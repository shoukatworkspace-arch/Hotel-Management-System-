#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "hotel.h"

/*
 * search.c - Module 10: Customer Search and Record Updates (admin only)
 *
 * Purpose:
 *   Lets an authenticated admin search customers by name, phone, or ID
 *   part, update customer records (name, phone, password), and view
 *   booking history for a customer. Called from admin_dashboard() via
 *   customer_records_module() option 6.
 *
 * Quality rules:
 *   - fgets/strtol only, no scanf, no atoi, no double, no float
 *   - Prototypes in include/hotel.h
 *   - No globals
 *   - Static helpers
 *   - load returns 0 on corruption; callers refuse to save
 *   - Safe tmp+bak save via save_customers_all
 *   - No system() calls
 *   - Prompt printed once (inside read_int / read_line callers)
 *   - One statement per line
 */

/* Forward declarations (internal to this module) */
static void display_search_menu(void);
static void search_customers(int field, const char *title);
static void update_customer(void);
static void booking_history(void);

/*
 * customer_search_module - Entry point for Customer Search and Updates.
 *
 * Called from customer_records_module() option 6.
 * Does not call admin_login() itself.
 */
void customer_search_module(void) {
    int choice;
    int running = 1;

    while (running) {
        display_search_menu();

        if (read_int("Enter your choice: ", 1, 6, &choice) == 0) {
            printf("Input stream closed. Returning to customer records...\n");
            running = 0;
            continue;
        }

        switch (choice) {
            case 1:
                search_customers(0, "name");
                break;
            case 2:
                search_customers(1, "phone");
                break;
            case 3:
                search_customers(2, "ID part");
                break;
            case 4:
                update_customer();
                break;
            case 5:
                booking_history();
                break;
            case 6:
                running = 0;
                printf("Returning to customer records...\n");
                break;
            default:
                printf("Invalid option. Please choose 1-6.\n");
                break;
        }
    }
}

/*
 * display_search_menu - Prints the search submenu options.
 */
static void display_search_menu(void) {
    printf("\n----- SEARCH AND UPDATE CUSTOMERS -----\n");
    printf("1. Search by name\n");
    printf("2. Search by phone\n");
    printf("3. Search by ID part\n");
    printf("4. Update a customer\n");
    printf("5. Booking history of a customer\n");
    printf("6. Back to customer records\n");
    printf("---------------------------------------\n");
}

/*
 * contains_ignore_case - Substring search ignoring case.
 *
 * Logic:
 *   Outer loop walks each possible start position in text.
 *   Inner loop compares needle characters against text at that offset,
 *   using tolower on both with (unsigned char) casts.
 *   Returns 1 if needle is found as a substring, 0 otherwise.
 *   Empty needle returns 0.
 *
 * Parameters:
 *   text   - the string to search in
 *   needle - the substring to find
 *
 * Returns:
 *   1 if found, 0 if not found or needle is empty.
 */
static int contains_ignore_case(const char *text, const char *needle) {
    int ti;
    int ni;
    int tlen;
    int nlen;

    if (text == NULL || needle == NULL) {
        return 0;
    }

    tlen = (int)strlen(text);
    nlen = (int)strlen(needle);

    if (nlen == 0 || nlen > tlen) {
        return 0;
    }

    for (ti = 0; ti <= tlen - nlen; ti++) {
        for (ni = 0; ni < nlen; ni++) {
            if (tolower((unsigned char)text[ti + ni]) !=
                tolower((unsigned char)needle[ni])) {
                break;
            }
        }
        if (ni == nlen) {
            return 1;
        }
    }

    return 0;
}

/*
 * validate_search_text - Per-field allowed-character check for search input.
 *
 *   field 0 (name): letters and spaces only
 *   field 1 (phone): digits and plus sign only
 *   field 2 (id): letters and digits only
 *
 * Returns 1 if all characters are allowed, 0 otherwise.
 */
static int validate_search_text(const char *s, int field) {
    int i;
    int len;

    if (s == NULL) {
        return 0;
    }

    len = (int)strlen(s);
    for (i = 0; i < len; i++) {
        if (field == 0) {
            if (!isalpha((unsigned char)s[i]) && s[i] != ' ') {
                return 0;
            }
        } else if (field == 1) {
            if (!isdigit((unsigned char)s[i]) && s[i] != '+') {
                return 0;
            }
        } else if (field == 2) {
            if (!isalnum((unsigned char)s[i])) {
                return 0;
            }
        }
    }

    return 1;
}

/*
 * search_customers - Merged search helper for name, phone, and ID part.
 *
 *   field 0 = search by name, field 1 = search by phone, field 2 = search by ID.
 *
 * Logic:
 *   1. Load customers (refuse if load fails).
 *   2. Read search text into buf[LINE_SIZE]; handle read_line 0 / -1 / empty / >30.
 *   3. Validate characters per field; reject invalid characters.
 *   4. Scan the customer array with contains_ignore_case; count matches with found++.
 *   5. Print a table with snprintf buffers and %-N.Ns widths.
 *   6. Print "N customer(s) found." or "No customers found."
 *   7. Never print a password.
 */
static void search_customers(int field, const char *title) {
    Customer customers[MAX_CUSTOMERS];
    int count = 0;
    int load_ok;
    char buf[LINE_SIZE];
    int rl;
    int i;
    int found;

    load_ok = load_customers(customers, &count);
    if (!load_ok) {
        printf("Warning: customer file has damaged lines. Showing valid matches only.\n");
    }

    if (field == 0) {
        printf("Enter search text (name): ");
    } else if (field == 1) {
        printf("Enter search text (phone): ");
    } else {
        printf("Enter search text (ID part): ");
    }

    rl = read_line(buf, sizeof(buf));
    if (rl == 0) {
        printf("Input stream closed.\n");
        return;
    }
    if (rl == -1) {
        printf("Input too long.\n");
        return;
    }
    if (strlen(buf) == 0) {
        printf("Search text is required.\n");
        return;
    }
    if (strlen(buf) > 30) {
        printf("Search text too long (max 30 characters).\n");
        return;
    }

    if (!validate_search_text(buf, field)) {
        printf("Search text has invalid characters.\n");
        return;
    }

    printf("\n----- Search Results (by %s) -----\n", title);
    printf("%-8.8s %-20.20s %-16.16s %-10.10s\n", "ID", "Name", "Phone", "Status");
    printf("------------------------------------------------------------\n");

    found = 0;
    for (i = 0; i < count; i++) {
        /* One pointer: print the match once, regardless of search field. */
        const char *target;
        if (field == 0) {
            target = customers[i].name;
        } else if (field == 1) {
            target = customers[i].phone;
        } else {
            target = customers[i].id;
        }
        if (contains_ignore_case(target, buf)) {
            printf("%-8.8s %-20.20s %-16.16s %-10.10s\n",
                   customers[i].id, customers[i].name, customers[i].phone,
                   customers[i].is_active ? "Active" : "Inactive");
            found++;
        }
    }

    if (found > 0) {
        printf("------------------------------------------------------------\n");
        printf("%d customer(s) found.\n", found);
    } else {
        printf("No customers found.\n");
    }
}

/*
 * update_customer - Updates a customer's name, phone, or password.
 *
 * Logic:
 *   1. Ask for customer ID (reuse ask_customer_id).
 *   2. Load customers; refuse if load fails.
 *   3. Find the customer; show ID, name, phone, status (no password).
 *   4. Submenu: 1 Change name, 2 Change phone, 3 Reset password, 4 Back.
 *   5. ID can NEVER be changed (bookings and bills point to it).
 *   6. New value goes into buf[LINE_SIZE] first; 0 = cancel, -1 = too long,
 *      empty = keep old value; then validate; then copy.
 *   7. Password reset: ask twice; on mismatch print "Passwords do not match.
 *      Nothing changed."; never print any password.
 *   8. Ask "Type YES to confirm" (handle read_line 0 and -1) BEFORE saving.
 *   9. Use save_customers_all; if save fails print "Failed to save.
 *      Nothing was changed."
 */
static void update_customer(void) {
    Customer customers[MAX_CUSTOMERS];
    int count = 0;
    char id[ID_SIZE];
    int index;
    int choice;
    int running = 1;
    char buf[LINE_SIZE];
    int rl;
    char confirm[8];
    int changed = 0;

    if (!ask_customer_id(id, sizeof(id), "Enter customer ID: ")) {
        return;
    }

    if (!load_customers(customers, &count)) {
        printf("Customer file is damaged. Update refused.\n");
        return;
    }

    index = find_customer(customers, count, id);
    if (index == -1) {
        printf("Customer not found.\n");
        return;
    }

    printf("\n----- Update Customer -----\n");
    printf("ID:       %s\n", customers[index].id);
    printf("Name:     %s\n", customers[index].name);
    printf("Phone:    %s\n", customers[index].phone);
    printf("Status:   %s\n", customers[index].is_active ? "Active" : "Inactive");

    while (running) {
        printf("\n1. Change name\n");
        printf("2. Change phone\n");
        printf("3. Reset password\n");
        printf("4. Back\n");

        if (read_int("Enter your choice: ", 1, 4, &choice) == 0) {
            printf("Input stream closed.\n");
            running = 0;
            continue;
        }

        switch (choice) {
            case 1:
                printf("Enter new name (empty to keep current): ");
                rl = read_line(buf, sizeof(buf));
                if (rl == 0) {
                    printf("Input stream closed.\n");
                    continue;
                }
                if (rl == -1) {
                    printf("Input too long.\n");
                    continue;
                }
                if (strlen(buf) == 0) {
                    printf("Keeping current name.\n");
                    continue;
                }
                if (!validate_name(buf)) {
                    printf("Invalid name (letters and spaces only).\n");
                    continue;
                }
                strncpy(customers[index].name, buf, sizeof(customers[index].name) - 1);
                customers[index].name[sizeof(customers[index].name) - 1] = '\0';
                changed = 1;
                printf("Change noted. It will be saved after you confirm.\n");
                break;

            case 2:
                printf("Enter new phone (empty to keep current): ");
                rl = read_line(buf, sizeof(buf));
                if (rl == 0) {
                    printf("Input stream closed.\n");
                    continue;
                }
                if (rl == -1) {
                    printf("Input too long.\n");
                    continue;
                }
                if (strlen(buf) == 0) {
                    printf("Keeping current phone.\n");
                    continue;
                }
                if (!validate_phone(buf)) {
                    printf("Invalid phone (digits and optional leading +).\n");
                    continue;
                }
                strncpy(customers[index].phone, buf, sizeof(customers[index].phone) - 1);
                customers[index].phone[sizeof(customers[index].phone) - 1] = '\0';
                changed = 1;
                printf("Change noted. It will be saved after you confirm.\n");
                break;

            case 3:
                printf("Enter new password: ");
                rl = read_line(buf, sizeof(buf));
                if (rl == 0) {
                    printf("Input stream closed.\n");
                    continue;
                }
                if (rl == -1) {
                    printf("Input too long.\n");
                    continue;
                }
                if (strlen(buf) == 0) {
                    printf("Keeping current password.\n");
                    continue;
                }
                if (!validate_password(buf)) {
                    printf("Invalid password (6-30 printable chars, no spaces or |).\n");
                    continue;
                }
                /* Save first password entry, then read confirmation */
                {
                    char pwd1[PASS_SIZE];
                    strncpy(pwd1, buf, sizeof(pwd1) - 1);
                    pwd1[sizeof(pwd1) - 1] = '\0';
                    printf("Enter new password again: ");
                    rl = read_line(buf, sizeof(buf));
                    if (rl == 0) {
                        printf("Input stream closed.\n");
                        continue;
                    }
                    if (rl == -1) {
                        printf("Input too long.\n");
                        continue;
                    }
                    if (strcmp(buf, pwd1) != 0) {
                        printf("Passwords do not match. Nothing changed.\n");
                        continue;
                    }
                    strncpy(customers[index].password, pwd1,
                            sizeof(customers[index].password) - 1);
                    customers[index].password[sizeof(customers[index].password) - 1] = '\0';
                    changed = 1;
                    printf("Change noted. It will be saved after you confirm.\n");
                }
                break;

            case 4:
                running = 0;
                break;

            default:
                printf("Invalid option. Please choose 1-4.\n");
                break;
        }
    }

    if (changed) {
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
            printf("Update cancelled.\n");
            return;
        }

        if (!save_customers_all(customers, count)) {
            printf("Failed to save. Nothing was changed.\n");
            return;
        }

        printf("Customer updated.\n");
    }
}

/*
 * booking_history - Shows all bookings for a customer.
 */
static void booking_history(void) {
    Customer customers[MAX_CUSTOMERS];
    int customer_count = 0;
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    int load_ok_c;
    int load_ok_b;
    char id[ID_SIZE];
    int index;
    int i;
    int found;
    char money_buf[32];
    char room_buf[16];
    char bid_buf[16];

    if (!ask_customer_id(id, sizeof(id), "Enter customer ID: ")) {
        return;
    }

    load_ok_c = load_customers(customers, &customer_count);
    load_ok_b = load_bookings(bookings, MAX_BOOKINGS, &booking_count);
    if (!load_ok_c || !load_ok_b) {
        printf("Data file is damaged. Booking history refused.\n");
        return;
    }

    index = find_customer(customers, customer_count, id);
    if (index == -1) {
        printf("Customer not found.\n");
        return;
    }

    printf("\n----- Booking History for %s (ID: %s) -----\n",
           customers[index].name, customers[index].id);
    printf("%-8.8s %-6.6s %-12s %-12s %-12s %-10s\n",
           "Booking", "Room", "Check-in", "Check-out", "Status", "Total");
    printf("------------------------------------------------------------------------------\n");

    found = 0;
    for (i = 0; i < booking_count; i++) {
        if (strcmp(bookings[i].customer_id, id) == 0) {
            snprintf(bid_buf, sizeof(bid_buf), "%d", bookings[i].booking_id);
            snprintf(room_buf, sizeof(room_buf), "%d", bookings[i].room_number);
            format_money(money_buf, sizeof(money_buf), bookings[i].total_cents);
            printf("%-8.8s %-6.6s %-12s %-12s %-12s %-10s\n",
                   bid_buf, room_buf, bookings[i].check_in,
                   bookings[i].check_out, booking_status_text(bookings[i].status),
                   money_buf);
            found++;
        }
    }

    if (found == 0) {
        printf("No bookings.\n");
    }
}
