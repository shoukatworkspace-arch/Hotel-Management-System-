#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include "hotel.h"

/*
 * booking.c - Module 7, Part A: Booking Data and Create Booking
 *
 * Purpose:
 *   Manages hotel room bookings. Customers can book a room for a date
 *   range. Bookings persist in data/bookings.txt.
 *
 * Quality rules:
 *   - fgets/strtol only, no scanf
 *   - Prototypes in include/hotel.h
 *   - #include "hotel.h"
 *   - No globals
 *   - Static helpers
 *   - sscanf scanset parsing
 *   - IDs uppercase
 *   - int price_cents / total_cents
 *   - Safe tmp+bak save with recovery (no system() calls)
 *   - load returns 0 on corruption; callers refuse to save
 *   - One statement per line
 */

/* Forward declarations (internal to this module) */
static void book_room(const char *customer_id);
static void my_bookings(const char *customer_id);
static void cancel_booking(const char *customer_id);

/*
 * load_bookings - Reads all booking records from BOOKING_FILE into an array.
 *
 * Parameters:
 *   list - output array (caller allocates max entries)
 *   max  - maximum number of entries the array can hold
 *   count - output pointer; set to the number of records read
 *
 * Returns:
 *   1 on success.
 *   0 if a corrupted line is found (warning printed to stderr).
 *
 * If the file does not exist yet (first run), count is set to 0 and we
 * return 1 (success, no records). This is not an error.
 *
 * Recovery: if bookings.txt is missing but bookings.bak exists, rename
 * it back and print "Recovered bookings.txt from backup."
 *
 * Parsing: each line is read with fgets, then split with sscanf scanset:
 *   booking_id|customer_id|room_number|check_in|check_out|status|total_cents
 * Unknown status, invalid dates, or check_out not after check_in are
 * treated as corrupted lines.
 */
int load_bookings(Booking *list, int max, int *count) {
    FILE *file;
    char line[LINE_SIZE];
    int n = 0;
    int corrupted = 0;
    int y, m, d;
    int line_no = 0;

    *count = 0;

    /* Recovery: if bookings.txt is missing but bookings.bak exists, restore it */
    file = fopen(BOOKING_FILE, "r");
    if (file == NULL) {
        if (errno == ENOENT) {
            FILE *bak = fopen("data/bookings.bak", "r");
            if (bak != NULL) {
                fclose(bak);
                if (rename("data/bookings.bak", BOOKING_FILE) == 0) {
                    printf("Recovered bookings.txt from backup.\n");
                    file = fopen(BOOKING_FILE, "r");
                    if (file == NULL) {
                        perror(BOOKING_FILE);
                        return 0;
                    }
                } else {
                    perror("Error restoring bookings.txt from backup");
                    return 0;
                }
            } else {
                /* File does not exist yet (first run) - not an error */
                return 1;
            }
        } else {
            perror(BOOKING_FILE);
            return 0;
        }
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        line_no++;
        /* Skip empty lines */
        if (line[0] == '\n' || line[0] == '\0') {
            continue;
        }

        if (n >= max) {
            fprintf(stderr, "Warning: more than %d booking records in file. Extra records ignored.\n", max);
            corrupted = 1;
            continue;
        }

        /* Parse pipe-delimited fields using sscanf scanset */
        int fields = sscanf(line, "%d|%19[^|]|%d|%10[^|]|%10[^|]|%d|%d",
                            &list[n].booking_id, list[n].customer_id,
                            &list[n].room_number, list[n].check_in,
                            list[n].check_out, &list[n].status,
                            &list[n].total_cents);

        if (fields < 7) {
            fprintf(stderr, "Warning: corrupted record at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        /* Validate status code */
        if (list[n].status != BOOKING_ACTIVE &&
            list[n].status != BOOKING_CANCELLED &&
            list[n].status != BOOKING_CHECKED_IN &&
            list[n].status != BOOKING_COMPLETED) {
            fprintf(stderr, "Warning: bad booking status at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        /* Validate dates */
        if (!parse_date(list[n].check_in, &y, &m, &d)) {
            fprintf(stderr, "Warning: bad check-in date at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }
        if (!parse_date(list[n].check_out, &y, &m, &d)) {
            fprintf(stderr, "Warning: bad check-out date at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        /* Validate check_out after check_in */
        if (days_between(y, m, d, y, m, d) >= 0) {
            /* need separate variables for check_in and check_out day numbers */
            int ci_y, ci_m, ci_d;
            int co_y, co_m, co_d;
            parse_date(list[n].check_in, &ci_y, &ci_m, &ci_d);
            parse_date(list[n].check_out, &co_y, &co_m, &co_d);
            if (days_between(ci_y, ci_m, ci_d, co_y, co_m, co_d) <= 0) {
                fprintf(stderr, "Warning: check-out not after check-in at line %d skipped.\n", line_no);
                corrupted = 1;
                continue;
            }
        }

        n++;
    }

    if (fclose(file) != 0) {
        perror("Error closing booking file");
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
 * save_bookings_all - Writes all booking records crash-safely.
 *
 * Logic:
 *   1. Remove any stale bookings.bak (bookings.txt still intact here).
 *   2. Open data/bookings.tmp for writing.
 *   3. Write every booking record, checking each fprintf result.
 *   4. Close the temp file, checking fclose result.
 *   5. Rename the temp file over data/bookings.txt.
 *      If rename fails, rename bookings.txt to bookings.bak first,
 *      then rename tmp to bookings.txt.
 *      If that also fails, restore from .bak, delete tmp, return 0.
 *   6. On success, delete bookings.bak.
 *
 * The original bookings.txt is never remove()'d directly.
 *
 * Parameters:
 *   list  - array of Booking structs to write
 *   count - number of valid entries
 *
 * Returns:
 *   1 on success, 0 on failure.
 */
int save_bookings_all(const Booking *list, int count) {
    FILE *tmp = NULL;

    /* Step 0: Remove any stale bookings.bak (bookings.txt still intact here). */
    if (remove("data/bookings.bak") != 0) {
        if (errno != ENOENT) {
            perror("Error removing stale bookings.bak");
            return 0;
        }
    }

    /* Step 1: Write to temp file first */
    tmp = fopen(BOOKING_TMP_FILE, "w");
    if (tmp == NULL) {
        perror("Error opening temp booking file");
        return 0;
    }

    /* Step 2: Write all records, checking each fprintf */
    for (int i = 0; i < count; i++) {
        int result = fprintf(tmp, "%d|%s|%d|%s|%s|%d|%d\n",
                             list[i].booking_id, list[i].customer_id,
                             list[i].room_number, list[i].check_in,
                             list[i].check_out, list[i].status,
                             list[i].total_cents);
        if (result < 0) {
            perror("Error writing to temp booking file");
            fclose(tmp);
            remove(BOOKING_TMP_FILE);
            return 0;
        }
    }

    /* Step 3: Close temp file, checking result */
    if (fclose(tmp) != 0) {
        perror("Error closing temp booking file");
        remove(BOOKING_TMP_FILE);
        return 0;
    }
    tmp = NULL;

    /* Step 4: Rename temp over original */
    if (rename(BOOKING_TMP_FILE, BOOKING_FILE) != 0) {
        /* Windows: rename fails if target exists; move original to .bak first */
        if (rename(BOOKING_FILE, "data/bookings.bak") != 0) {
            perror("Error moving bookings.txt to bookings.bak");
            remove(BOOKING_TMP_FILE);
            return 0;
        }

        if (rename(BOOKING_TMP_FILE, BOOKING_FILE) != 0) {
            perror("Error renaming temp booking file to bookings.txt");

            /* Restore original from .bak */
            if (rename("data/bookings.bak", BOOKING_FILE) != 0) {
                perror("Error restoring bookings.txt from bookings.bak");
            }
            remove(BOOKING_TMP_FILE);
            return 0;
        }

        /* Second rename succeeded; delete the .bak safety copy */
        remove("data/bookings.bak");
    }

    return 1;
}

/*
 * find_booking - Finds the index of a booking by booking_id.
 *
 * Parameters:
 *   list   - array of Booking structs
 *   count  - number of valid entries
 *   booking_id - the booking ID to look for
 *
 * Returns:
 *   Index of the booking in the array, or -1 if not found.
 */
int find_booking(const Booking *list, int count, int booking_id) {
    for (int i = 0; i < count; i++) {
        if (list[i].booking_id == booking_id) {
            return i;
        }
    }
    return -1;
}

/*
 * dates_overlap - Checks if two date ranges overlap (half-open ranges).
 *
 * A range [in, out) includes the check-in day but not the check-out day.
 * Two ranges overlap if: in1 < out2 && in2 < out1
 * This means check-out day equals next check-in day is NOT an overlap
 * (back-to-back stays are allowed).
 *
 * Parameters:
 *   in1, out1 - first date range (YYYY-MM-DD)
 *   in2, out2 - second date range (YYYY-MM-DD)
 *
 * Returns:
 *   1 if the ranges overlap, 0 otherwise.
 *   Returns 0 if either date is invalid.
 */
int dates_overlap(const char *in1, const char *out1, const char *in2, const char *out2) {
    int y1, m1, d1;
    int y2, m2, d2;
    int y3, m3, d3;
    int y4, m4, d4;

    if (!parse_date(in1, &y1, &m1, &d1)) {
        return 0;
    }
    if (!parse_date(out1, &y2, &m2, &d2)) {
        return 0;
    }
    if (!parse_date(in2, &y3, &m3, &d3)) {
        return 0;
    }
    if (!parse_date(out2, &y4, &m4, &d4)) {
        return 0;
    }

    /* Days from reference point (year 1, month 1, day 1) */
    long s1 = days_between(1, 1, 1, y1, m1, d1);
    long e1 = days_between(1, 1, 1, y2, m2, d2);
    long s2 = days_between(1, 1, 1, y3, m3, d3);
    long e2 = days_between(1, 1, 1, y4, m4, d4);

    /* Half-open overlap: [s1, e1) overlaps [s2, e2) if s1 < e2 && s2 < e1 */
    if (s1 < e2 && s2 < e1) {
        return 1;
    }
    return 0;
}

/*
 * booking_status_text - Converts a booking status code to text.
 *
 * Parameters:
 *   status - booking status code
 *
 * Returns:
 *   Pointer to a static string: "Active", "Cancelled", "Checked-in", "Completed", or "Unknown".
 */
const char *booking_status_text(int status) {
    switch (status) {
        case BOOKING_ACTIVE:     return "Active";
        case BOOKING_CANCELLED:  return "Cancelled";
        case BOOKING_CHECKED_IN: return "Checked-in";
        case BOOKING_COMPLETED:  return "Completed";
        default:                 return "Unknown";
    }
}

/*
 * customer_has_any_booking - Checks if a customer has ANY booking record.
 *
 * Parameters:
 *   list       - array of Booking structs
 *   count      - number of valid entries
 *   customer_id - the customer ID to check
 *
 * Returns:
 *   1 if the customer has any booking record, 0 otherwise.
 */
int customer_has_any_booking(const Booking *list, int count, const char *customer_id) {
    for (int i = 0; i < count; i++) {
        if (strcmp(list[i].customer_id, customer_id) == 0) {
            return 1;
        }
    }
    return 0;
}

/*
 * room_has_any_booking - Checks if a room has ANY booking record.
 *
 * Parameters:
 *   list        - array of Booking structs
 *   count       - number of valid entries
 *   room_number - the room number to check
 *
 * Returns:
 *   1 if the room has any booking record, 0 otherwise.
 */
int room_has_any_booking(const Booking *list, int count, int room_number) {
    for (int i = 0; i < count; i++) {
        if (list[i].room_number == room_number) {
            return 1;
        }
    }
    return 0;
}

/*
 * customer_has_open_booking - Checks if a customer has an open booking.
 *
 * An open booking has status ACTIVE or CHECKED_IN.
 *
 * Parameters:
 *   list       - array of Booking structs
 *   count      - number of valid entries
 *   customer_id - the customer ID to check
 *
 * Returns:
 *   1 if the customer has an open booking, 0 otherwise.
 */
int customer_has_open_booking(const Booking *list, int count, const char *customer_id) {
    for (int i = 0; i < count; i++) {
        if (strcmp(list[i].customer_id, customer_id) == 0 &&
            (list[i].status == BOOKING_ACTIVE || list[i].status == BOOKING_CHECKED_IN)) {
            return 1;
        }
    }
    return 0;
}

/*
 * room_free_for_dates - Checks if a room is free for a date range.
 *
 * A room is free if:
 *   1. It exists in the rooms array
 *   2. Its status is not ROOM_MAINTENANCE
 *   3. No ACTIVE or CHECKED_IN booking overlaps the dates
 *
 * Parameters:
 *   list        - array of Booking structs (all bookings)
 *   count       - number of valid entries in the array
 *   rooms       - array of Room structs
 *   room_count  - number of valid entries in the rooms array
 *   room_number - the room number to check
 *   in          - check-in date (YYYY-MM-DD)
 *   out         - check-out date (YYYY-MM-DD)
 *
 * Returns:
 *   1 if the room is free, 0 otherwise.
 */
int room_free_for_dates(const Booking *list, int count, const Room *rooms, int room_count, int room_number, const char *in, const char *out) {
    int room_exists = 0;
    int room_maintenance = 0;

    /* Check room existence and maintenance status from rooms array */
    for (int i = 0; i < room_count; i++) {
        if (rooms[i].room_number == room_number) {
            room_exists = 1;
            if (rooms[i].status == ROOM_MAINTENANCE) {
                room_maintenance = 1;
            }
            break;
        }
    }

    if (!room_exists) {
        return 0;
    }

    if (room_maintenance) {
        return 0;
    }

    /* Check for overlapping ACTIVE or CHECKED_IN bookings */
    for (int i = 0; i < count; i++) {
        if (list[i].room_number != room_number) {
            continue;
        }
        if (list[i].status != BOOKING_ACTIVE && list[i].status != BOOKING_CHECKED_IN) {
            continue;
        }
        if (dates_overlap(in, out, list[i].check_in, list[i].check_out)) {
            return 0;
        }
    }

    return 1;
}

/*
 * customer_portal_module - Entry point for the Customer Portal.
 *
 * First shows a Register/Login/Back menu. Register calls customer_register().
 * Login calls customer_login(); on success opens the logged-in menu:
 *   Book a room, My bookings, Cancel a booking, Logout.
 * Only option 1 (Book a room) is implemented; others print "coming next".
 */
void customer_portal_module(void) {
    int choice;
    int running = 1;
    int logged_in = 0;
    char customer_id[ID_SIZE];

    /* Phase 1: Register / Login / Back menu */
    while (running && !logged_in) {
        printf("\n---------- CUSTOMER PORTAL ----------\n");
        printf("1. Register new account\n");
        printf("2. Login to existing account\n");
        printf("3. Back to main menu\n");
        printf("-------------------------------------\n");

        if (read_int("Enter your choice: ", 1, 3, &choice) == 0) {
            printf("Input stream closed. Returning to main menu...\n");
            running = 0;
            continue;
        }

        switch (choice) {
            case CUSTOMER_MENU_REGISTER:
                customer_register();
                break;
            case CUSTOMER_MENU_LOGIN: {
                int login_result = customer_login(customer_id, sizeof(customer_id));
                if (login_result == 1) {
                    logged_in = 1;
                }
                break;
            }
            case CUSTOMER_MENU_BACK:
                running = 0;
                printf("Returning to main menu...\n");
                break;
            default:
                printf("Invalid option. Please choose 1, 2, or 3.\n");
                break;
        }
    }

    /* Phase 2: Logged-in menu */
    while (running && logged_in) {
        printf("\n---------- CUSTOMER PORTAL ----------\n");
        printf("1. Book a room\n");
        printf("2. My bookings\n");
        printf("3. Cancel a booking\n");
        printf("4. Logout\n");
        printf("-------------------------------------\n");

        if (read_int("Enter your choice: ", 1, 4, &choice) == 0) {
            printf("Input stream closed. Returning to main menu...\n");
            running = 0;
            continue;
        }

        switch (choice) {
            case BOOKING_MENU_BOOK:
                book_room(customer_id);
                break;
            case BOOKING_MENU_MY_BOOKINGS:
                my_bookings(customer_id);
                break;
            case BOOKING_MENU_CANCEL:
                cancel_booking(customer_id);
                break;
            case BOOKING_MENU_LOGOUT:
                running = 0;
                printf("Logged out. Returning to main menu...\n");
                break;
            default:
                printf("Invalid option. Please choose 1-4.\n");
                break;
        }
    }
}

/*
 * my_bookings - Shows this customer's bookings.
 */
static void my_bookings(const char *customer_id) {
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;

    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }

    printf("\n----- My Bookings -----\n");
    printf("%-10.10s %-10.10s %-12.12s %-12.12s %-10.10s %-10.10s\n",
           "ID", "Room No.", "Check-in", "Check-out", "Status", "Total");
    printf("------------------------------------------------------------------------------\n");

    int found = 0;
    for (int i = 0; i < booking_count; i++) {
        if (strcmp(bookings[i].customer_id, customer_id) == 0) {
            char id_buf[16];
            char price_buf[16];
            char room_buf[16];
            snprintf(id_buf, sizeof(id_buf), "%d", bookings[i].booking_id);
            snprintf(room_buf, sizeof(room_buf), "%d", bookings[i].room_number);
            snprintf(price_buf, sizeof(price_buf), "$%d.%02d",
                     bookings[i].total_cents / 100, bookings[i].total_cents % 100);
            printf("%-10.10s %-10.10s %-12.12s %-12.12s %-10.10s %-10.10s\n",
                   id_buf, room_buf, bookings[i].check_in,
                   bookings[i].check_out,
                   booking_status_text(bookings[i].status), price_buf);
            found = 1;
        }
    }

    if (!found) {
        printf("You have no bookings.\n");
    }
}

/*
 * book_room - Books a room for a logged-in customer.
 *
 * Logic:
 *   1. Load all rooms from ROOM_FILE.
 *   2. Ask for check-in date (parse_date).
 *   3. Ask for check-out date (parse_date, must be after check-in).
 *   4. Check max stay (30 nights).
 *   5. Show all free rooms for the date range (room_free_for_dates).
 *   6. Ask for room number.
 *   7. Verify room is free again (double-check).
 *   8. Compute total = nights * price_cents (use long, check overflow).
 *   9. Show summary.
 *   10. Ask "Type YES to confirm".
 *   11. Re-check customer is_active with find_customer() before saving.
 *   12. Append the booking to BOOKING_FILE via save_bookings_all().
 */
static void book_room(const char *customer_id) {
    Room rooms[MAX_ROOMS];
    int room_count = 0;
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;

    Customer customers[MAX_CUSTOMERS];
    int customer_count = 0;

    char buf[LINE_SIZE];
    char check_in[11];
    char check_out[11];
    char price_buf[16];
    int room_number;
    int nights;
    long total_cents_long;
    char confirm[8];
    int ci_y, ci_m, ci_d;
    int co_y, co_m, co_d;
    int room_price_cents = 0;

    /* Load customer record to verify is_active */
    if (!load_customers(customers, &customer_count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return;
    }

    /* Re-check customer is_active with find_customer() */
    int cust_index = find_customer(customers, customer_count, customer_id);
    if (cust_index == -1) {
        printf("Customer not found.\n");
        return;
    }
    if (customers[cust_index].is_active == 0) {
        printf("Customer account is inactive. Cannot book.\n");
        return;
    }

    /* Load all rooms */
    if (!load_rooms(rooms, &room_count)) {
        printf("Failed to load room records.\n");
        return;
    }

    if (room_count == 0) {
        printf("No rooms available.\n");
        return;
    }

    /* Load all existing bookings */
    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }

    /* ---- Check-in date ---- */
    printf("\n----- Book a Room -----\n");
    printf("Customer: %s (ID: %s)\n",
           customers[cust_index].name, customer_id);

    printf("Enter check-in date (YYYY-MM-DD): ");
    if (read_line(buf, sizeof(buf)) == 0) {
        printf("Booking cancelled.\n");
        return;
    }
    if (strlen(buf) == 0) {
        printf("Booking cancelled.\n");
        return;
    }
    if (strlen(buf) != 10) {
        printf("Invalid check-in date.\n");
        return;
    }
    strncpy(check_in, buf, 10);
    check_in[10] = '\0';
    if (!parse_date(check_in, &ci_y, &ci_m, &ci_d)) {
        printf("Invalid check-in date.\n");
        return;
    }

    /* Check-in must not be in the past */
    {
        char today_str[11];
        int t_y, t_m, t_d;
        today_date(today_str, sizeof(today_str));
        parse_date(today_str, &t_y, &t_m, &t_d);
        if (days_between(t_y, t_m, t_d, ci_y, ci_m, ci_d) < 0) {
            printf("Check-in date is in the past.\n");
            return;
        }
    }

    /* ---- Check-out date ---- */
    printf("Enter check-out date (YYYY-MM-DD): ");
    if (read_line(buf, sizeof(buf)) == 0) {
        printf("Booking cancelled.\n");
        return;
    }
    if (strlen(buf) == 0) {
        printf("Booking cancelled.\n");
        return;
    }
    if (strlen(buf) != 10) {
        printf("Invalid check-out date.\n");
        return;
    }
    strncpy(check_out, buf, 10);
    check_out[10] = '\0';
    if (!parse_date(check_out, &co_y, &co_m, &co_d)) {
        printf("Invalid check-out date.\n");
        return;
    }

    /* Check-out must be after check-in */
    nights = days_between(ci_y, ci_m, ci_d, co_y, co_m, co_d);

    if (nights <= 0) {
        printf("Check-out must be after check-in.\n");
        return;
    }

    /* Max stay 30 nights */
    if (nights > MAX_STAY_NIGHTS) {
        printf("Maximum stay is %d nights.\n", MAX_STAY_NIGHTS);
        return;
    }

    /* ---- Show free rooms ---- */
    printf("\nFree rooms for %s to %s:\n", check_in, check_out);
    printf("%-10s %-12s %-12s\n", "Room No.", "Type", "Price/Night");
    printf("--------------------------------------------\n");

    int free_count = 0;
    for (int i = 0; i < room_count; i++) {
        if (room_free_for_dates(bookings, booking_count, rooms, room_count, rooms[i].room_number, check_in, check_out)) {
            snprintf(price_buf, sizeof(price_buf), "$%d.%02d",
                     rooms[i].price_cents / 100, rooms[i].price_cents % 100);
            printf("%-10d %-12s %-12s\n",
                   rooms[i].room_number, rooms[i].type,
                   price_buf);
            free_count++;
        }
    }

    if (free_count == 0) {
        printf("No free rooms for the selected dates.\n");
        return;
    }

    /* ---- Ask for room number ---- */
    printf("Enter room number: ");
    if (read_int("", 1, 9999, &room_number) == 0) {
        printf("Booking cancelled.\n");
        return;
    }

    /* ---- Verify room is free again (double-check) ---- */
    if (!room_free_for_dates(bookings, booking_count, rooms, room_count, room_number, check_in, check_out)) {
        printf("Room %d is no longer available for the selected dates.\n", room_number);
        return;
    }

    /* ---- Find room price ---- */
    for (int i = 0; i < room_count; i++) {
        if (rooms[i].room_number == room_number) {
            room_price_cents = rooms[i].price_cents;
            break;
        }
    }

    /* ---- Compute total = nights * price_cents (use long, check overflow) ---- */
    total_cents_long = (long)nights * (long)room_price_cents;
    if (total_cents_long > 2147483647L || total_cents_long < 0) {
        printf("Price computation overflow.\n");
        return;
    }

    /* ---- Show summary ---- */
    printf("\n----- Booking Summary -----\n");
    printf("Customer:    %s\n", customers[cust_index].name);
    printf("Customer ID: %s\n", customer_id);
    printf("Room:        %d\n", room_number);
    printf("Check-in:    %s\n", check_in);
    printf("Check-out:   %s\n", check_out);
    printf("Nights:      %d\n", nights);
    printf("Price/night: $%d.%02d\n", room_price_cents / 100, room_price_cents % 100);
    printf("Total:       $%ld.%02d\n", total_cents_long / 100, (int)(total_cents_long % 100));

    /* ---- Confirm ---- */
    printf("Type YES to confirm: ");
    int rl = read_line(buf, sizeof(buf));
    if (rl == 0) {
        printf("Booking cancelled.\n");
        return;
    }
    if (rl == -1) {
        printf("Input too long.\n");
        return;
    }
    if (strlen(buf) == 0) {
        printf("Booking cancelled.\n");
        return;
    }
    if (strlen(buf) > sizeof(confirm) - 1) {
        printf("Input too long.\n");
        return;
    }
    strncpy(confirm, buf, sizeof(confirm) - 1);
    confirm[sizeof(confirm) - 1] = '\0';
    if (strcmp(confirm, "YES") != 0) {
        printf("Booking cancelled.\n");
        return;
    }

    /* ---- Create booking record ---- */
    if (booking_count >= MAX_BOOKINGS) {
        printf("Booking list is full.\n");
        return;
    }
    int new_booking_id = 1;
    for (int i = 0; i < booking_count; i++) {
        if (bookings[i].booking_id >= new_booking_id) {
            new_booking_id = bookings[i].booking_id + 1;
        }
    }

    Booking new_booking;
    new_booking.booking_id = new_booking_id;
    strncpy(new_booking.customer_id, customer_id, ID_SIZE - 1);
    new_booking.customer_id[ID_SIZE - 1] = '\0';
    new_booking.room_number = room_number;
    strncpy(new_booking.check_in, check_in, 10);
    new_booking.check_in[10] = '\0';
    strncpy(new_booking.check_out, check_out, 10);
    new_booking.check_out[10] = '\0';
    new_booking.status = BOOKING_ACTIVE;
    new_booking.total_cents = (int)total_cents_long;

    /* ---- Add booking to array and save all crash-safely ---- */
    bookings[booking_count] = new_booking;
    booking_count++;

    if (!save_bookings_all(bookings, booking_count)) {
        printf("Failed to save booking.\n");
        return;
    }

    printf("Booking confirmed! Booking ID: %d\n", new_booking.booking_id);
}

/*
 * cancel_booking - Cancels an ACTIVE booking for a customer.
 *
 * Parameters:
 *   customer_id - the ID of the logged-in customer
 */
static void cancel_booking(const char *customer_id) {
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;

    char buf[LINE_SIZE];
    int booking_id;
    int index;
    char confirm[8];

    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }

    /* List this customer's ACTIVE bookings */
    printf("\n----- My Active Bookings -----\n");
    printf("%-10.10s %-10.10s %-12.12s %-12.12s %-10.10s\n",
           "ID", "Room No.", "Check-in", "Check-out", "Total");
    printf("------------------------------------------------------\n");

    int active_count = 0;
    for (int i = 0; i < booking_count; i++) {
        if (strcmp(bookings[i].customer_id, customer_id) == 0 &&
            bookings[i].status == BOOKING_ACTIVE) {
            char id_buf[16];
            char price_buf[16];
            char room_buf[16];
            snprintf(id_buf, sizeof(id_buf), "%d", bookings[i].booking_id);
            snprintf(room_buf, sizeof(room_buf), "%d", bookings[i].room_number);
            snprintf(price_buf, sizeof(price_buf), "$%d.%02d",
                     bookings[i].total_cents / 100, bookings[i].total_cents % 100);
            printf("%-10.10s %-10.10s %-12.12s %-12.12s %-10.10s\n",
                   id_buf, room_buf, bookings[i].check_in,
                   bookings[i].check_out, price_buf);
            active_count++;
        }
    }

    if (active_count == 0) {
        printf("You have no active bookings.\n");
        return;
    }

    /* Ask for booking ID */
    if (read_int("Enter booking ID to cancel: ", 1, 999999, &booking_id) == 0) {
        printf("Booking cancellation cancelled.\n");
        return;
    }

    index = find_booking(bookings, booking_count, booking_id);
    if (index == -1) {
        printf("Booking not found.\n");
        return;
    }

    /* Verify this customer owns the booking */
    if (strcmp(bookings[index].customer_id, customer_id) != 0) {
        printf("Booking not found.\n");
        return;
    }

    /* Only ACTIVE bookings can be cancelled */
    if (bookings[index].status != BOOKING_ACTIVE) {
        printf("Cannot cancel: booking is %s.\n",
               booking_status_text(bookings[index].status));
        return;
    }

    /* Confirm */
    printf("Type YES to confirm: ");
    int rl = read_line(buf, sizeof(buf));
    if (rl == 0) {
        printf("Booking cancellation cancelled.\n");
        return;
    }
    if (rl == -1) {
        printf("Input too long.\n");
        return;
    }
    if (strlen(buf) == 0) {
        printf("Booking cancellation cancelled.\n");
        return;
    }
    if (strlen(buf) > sizeof(confirm) - 1) {
        printf("Input too long.\n");
        return;
    }
    strncpy(confirm, buf, sizeof(confirm) - 1);
    confirm[sizeof(confirm) - 1] = '\0';
    if (strcmp(confirm, "YES") != 0) {
        printf("Booking cancellation cancelled.\n");
        return;
    }

    /* Cannot cancel on or after the check-in day */
    {
        char today_str[11];
        int t_y, t_m, t_d;
        int ci_y, ci_m, ci_d;
        today_date(today_str, sizeof(today_str));
        parse_date(today_str, &t_y, &t_m, &t_d);
        parse_date(bookings[index].check_in, &ci_y, &ci_m, &ci_d);
        if (days_between(t_y, t_m, t_d, ci_y, ci_m, ci_d) <= 0) {
            printf("Cannot cancel on or after the check-in day. Please contact the front desk.\n");
            return;
        }
    }

    /* Cancel the booking */
    bookings[index].status = BOOKING_CANCELLED;

    if (!save_bookings_all(bookings, booking_count)) {
        printf("Failed to save cancellation.\n");
        return;
    }

    printf("Booking %d cancelled. The dates are free again.\n", booking_id);
}