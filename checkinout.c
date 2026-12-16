#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hotel.h"

/*
 * checkinout.c - Module 8: Check-in and Check-out (admin only)
 *
 * Purpose:
 *   Lets an authenticated admin check guests in and out, view today's
 *   arrivals, and view current guests. Two data files change together
 *   (bookings.txt and rooms.txt) so a static helper saves rooms first,
 *   then bookings, with rollback if the bookings save fails.
 *
 * Quality rules:
 *   - fgets/strtol only, no scanf, no atoi
 *   - Prototypes in include/hotel.h
 *   - #include "hotel.h"
 *   - No globals
 *   - Static helpers
 *   - load returns 0 on corruption; callers refuse to save
 *   - Safe save (save_rooms_all / save_bookings_all)
 *   - No system() calls
 *   - read_int prints the prompt (no extra printf before it)
 *   - One statement per line
 */

/* Forward declarations (internal to this module) */
static void check_in_guest(void);
static void check_out_guest(void);
static void show_arrivals(void);
static void show_current_guests(void);
static void cancel_no_show_booking(void);
static int save_both(Room *rooms, int room_count, int room_index,
                     int old_room_status, Booking *bookings, int booking_count);

/*
 * checkinout_module - Entry point for the Check-in / Check-out module.
 *
 * Called from admin_dashboard() after successful admin_login().
 * Does not call admin_login() itself.
 */
void checkinout_module(void) {
    int choice;
    int running = 1;

    while (running) {
        printf("\n---------- CHECK-IN / CHECK-OUT ----------\n");
        printf("1. Check in a guest\n");
        printf("2. Check out a guest\n");
        printf("3. Today's arrivals\n");
        printf("4. Current guests\n");
        printf("5. Cancel a no-show booking (admin)\n");
        printf("6. Back to admin panel\n");
        printf("------------------------------------------\n");

        if (read_int("Enter your choice: ", 1, 6, &choice) == 0) {
            printf("Input stream closed. Returning to admin panel...\n");
            running = 0;
            continue;
        }

        switch (choice) {
            case 1:
                check_in_guest();
                break;
            case 2:
                check_out_guest();
                break;
            case 3:
                show_arrivals();
                break;
            case 4:
                show_current_guests();
                break;
            case 5:
                cancel_no_show_booking();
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
 * save_both - Saves rooms first, then bookings, with rollback.
 *
 * Logic:
 *   1. Save rooms via save_rooms_all().
 *   2. Save bookings via save_bookings_all().
 *   3. If bookings save fails, restore the room status in memory and
 *      save the rooms again to revert the file.
 *   4. If that rollback save also fails, print DATA INCONSISTENT.
 *
 * Two files cannot be saved atomically on most filesystems: rename()
 * of one file and rename() of another are separate operations, so a
 * crash between them leaves one file updated and the other stale.
 * Rooms are saved first because the booking references the room; if
 * we saved bookings first and the rooms save then failed, we'd have
 * a checked-in booking with an available room (inconsistent state).
 * Saving rooms first means a failed bookings save can be rolled back
 * by restoring the room status.
 *
 * Parameters:
 *   rooms          - array of Room structs
 *   room_count     - number of valid entries
 *   room_index     - index of the modified room (-1 if none)
 *   old_room_status - previous status of the modified room
 *   bookings       - array of Booking structs
 *   booking_count  - number of valid entries
 *
 * Returns:
 *   1 on success, 0 on failure.
 */
static int save_both(Room *rooms, int room_count, int room_index,
                     int old_room_status, Booking *bookings, int booking_count) {
    if (room_index != -1) {
        if (!save_rooms_all(rooms, room_count)) {
            printf("Failed to save room records.\n");
            return 0;
        }
    }

    if (!save_bookings_all(bookings, booking_count)) {
        if (room_index != -1) {
            rooms[room_index].status = old_room_status;
            if (!save_rooms_all(rooms, room_count)) {
                printf("DATA INCONSISTENT: please contact the administrator.\n");
            }
        }
        return 0;
    }

    return 1;
}

/*
 * check_in_guest - Checks a guest into an ACTIVE booking.
 */
static void check_in_guest(void) {
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    Room rooms[MAX_ROOMS];
    int room_count = 0;
    Customer customers[MAX_CUSTOMERS];
    int customer_count = 0;

    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }
    if (!load_rooms(rooms, &room_count)) {
        printf("Failed to load room records.\n");
        return;
    }
    if (!load_customers(customers, &customer_count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return;
    }

    int booking_id;
    if (read_int("Enter booking ID to check in: ", 1, 999999, &booking_id) == 0) {
        printf("Input stream closed.\n");
        return;
    }

    int index = find_booking(bookings, booking_count, booking_id);
    if (index == -1) {
        printf("Booking not found.\n");
        return;
    }

    if (bookings[index].status != BOOKING_ACTIVE) {
        printf("Booking is %s.\n", booking_status_text(bookings[index].status));
        return;
    }

    char today_str[11];
    int t_y, t_m, t_d;
    int ci_y, ci_m, ci_d;
    int co_y, co_m, co_d;
    today_date(today_str, sizeof(today_str));
    parse_date(today_str, &t_y, &t_m, &t_d);
    parse_date(bookings[index].check_in, &ci_y, &ci_m, &ci_d);
    parse_date(bookings[index].check_out, &co_y, &co_m, &co_d);

    if (days_between(t_y, t_m, t_d, ci_y, ci_m, ci_d) > 0) {
        printf("Too early to check in. Check-in date is %s.\n",
               bookings[index].check_in);
        return;
    }
    if (days_between(t_y, t_m, t_d, co_y, co_m, co_d) <= 0) {
        printf("This booking has expired.\n");
        return;
    }

    int room_index = find_room(rooms, room_count, bookings[index].room_number);
    if (room_index == -1) {
        printf("Room %d not found.\n", bookings[index].room_number);
        return;
    }

    if (rooms[room_index].status == ROOM_MAINTENANCE) {
        printf("Room is under maintenance.\n");
        return;
    }
    if (rooms[room_index].status == ROOM_OCCUPIED) {
        printf("Room is still occupied.\n");
        return;
    }
    if (rooms[room_index].status != ROOM_AVAILABLE) {
        printf("Room is not available.\n");
        return;
    }

    int cust_index = find_customer(customers, customer_count, bookings[index].customer_id);
    const char *guest_name = (cust_index != -1) ? customers[cust_index].name : "Unknown";

    printf("\n----- Check-in Summary -----\n");
    printf("Guest:      %s\n", guest_name);
    printf("Room:       %d\n", bookings[index].room_number);
    printf("Check-in:   %s\n", bookings[index].check_in);
    printf("Check-out:  %s\n", bookings[index].check_out);

    printf("Type YES to confirm: ");
    char confirm[8];
    int rl = read_line(confirm, sizeof(confirm));
    if (rl == 0) {
        printf("Input stream closed.\n");
        return;
    }
    if (rl == -1) {
        printf("Input too long.\n");
        return;
    }
    if (strcmp(confirm, "YES") != 0) {
        printf("Check-in cancelled.\n");
        return;
    }

    int old_room_status = rooms[room_index].status;

    bookings[index].status = BOOKING_CHECKED_IN;
    rooms[room_index].status = ROOM_OCCUPIED;

    if (!save_both(rooms, room_count, room_index, old_room_status,
                   bookings, booking_count)) {
        printf("Failed to save. Nothing was changed. (room status rolled back)\n");
        return;
    }

    printf("Guest checked in to room %d.\n", bookings[index].room_number);
}

/*
 * check_out_guest - Checks a guest out of a CHECKED_IN booking.
 */
static void check_out_guest(void) {
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    Room rooms[MAX_ROOMS];
    int room_count = 0;

    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }
    if (!load_rooms(rooms, &room_count)) {
        printf("Failed to load room records.\n");
        return;
    }

    int booking_id;
    if (read_int("Enter booking ID to check out: ", 1, 999999, &booking_id) == 0) {
        printf("Input stream closed.\n");
        return;
    }

    int index = find_booking(bookings, booking_count, booking_id);
    if (index == -1) {
        printf("Booking not found.\n");
        return;
    }

    if (bookings[index].status != BOOKING_CHECKED_IN) {
        printf("Booking is %s.\n", booking_status_text(bookings[index].status));
        return;
    }

    printf("Type YES to confirm: ");
    char confirm[8];
    int rl = read_line(confirm, sizeof(confirm));
    if (rl == 0) {
        printf("Input stream closed.\n");
        return;
    }
    if (rl == -1) {
        printf("Input too long.\n");
        return;
    }
    if (strcmp(confirm, "YES") != 0) {
        printf("Check-out cancelled.\n");
        return;
    }

    int room_index = find_room(rooms, room_count, bookings[index].room_number);
    int old_room_status = ROOM_AVAILABLE;
    if (room_index != -1) {
        old_room_status = rooms[room_index].status;
    }

    bookings[index].status = BOOKING_COMPLETED;
    if (room_index != -1) {
        rooms[room_index].status = ROOM_AVAILABLE;
    }

    if (!save_both(rooms, room_count, room_index, old_room_status,
                   bookings, booking_count)) {
        printf("Failed to save. Nothing was changed. (room status rolled back)\n");
        return;
    }

    char today_str[11];
    int t_y, t_m, t_d;
    int ci_y, ci_m, ci_d;
    int co_y, co_m, co_d;
    today_date(today_str, sizeof(today_str));
    parse_date(today_str, &t_y, &t_m, &t_d);
    parse_date(bookings[index].check_in, &ci_y, &ci_m, &ci_d);
    parse_date(bookings[index].check_out, &co_y, &co_m, &co_d);

    int diff = days_between(t_y, t_m, t_d, co_y, co_m, co_d);
    if (diff > 0) {
        printf("Early check-out.\n");
    } else if (diff < 0) {
        printf("Late check-out: %d extra night(s), the extra nights are included in the bill.\n", -diff);
    }

    /* Auto-generate bill for this checked-out booking (one bill per booking). */
    {
        Bill bills[MAX_BILLS];
        int bill_count = 0;
        if (!load_bills(bills, MAX_BILLS, &bill_count)) {
            printf("Guest checked out, but the bill could not be created. Use Billing > Generate missing bill (if the bill file is damaged, contact the administrator).\n");
        } else if (find_bill(bills, bill_count, bookings[index].booking_id) == -1) {
            int nights = days_between(ci_y, ci_m, ci_d, co_y, co_m, co_d);
            int rate_cents = bookings[index].total_cents / nights;
            char departure[11];
            today_date(departure, sizeof(departure));
            int d_y, d_m, d_d;
            parse_date(departure, &d_y, &d_m, &d_d);
            int extra_nights = days_between(co_y, co_m, co_d, d_y, d_m, d_d);
            if (extra_nights < 0) {
                extra_nights = 0;
            }
            if (extra_nights > MAX_STAY_NIGHTS) {
                extra_nights = MAX_STAY_NIGHTS;
            }

            long subtotal_long = (long)bookings[index].total_cents + (long)extra_nights * rate_cents;
            long tax_long = (subtotal_long * TAX_PERCENT + 50) / 100;
            long total_long = subtotal_long + tax_long;

            if (subtotal_long > 2147483647L || tax_long > 2147483647L || total_long > 2147483647L) {
                printf("Guest checked out, but the bill could not be created. Use Billing > Generate missing bill (if the bill file is damaged, contact the administrator).\n");
            } else {
                Bill new_bill;
                new_bill.booking_id = bookings[index].booking_id;
                strncpy(new_bill.customer_id, bookings[index].customer_id, ID_SIZE - 1);
                new_bill.customer_id[ID_SIZE - 1] = '\0';
                new_bill.room_number = bookings[index].room_number;
                new_bill.nights = nights;
                new_bill.rate_cents = rate_cents;
                new_bill.extra_nights = extra_nights;
                new_bill.subtotal_cents = (int)subtotal_long;
                new_bill.tax_cents = (int)tax_long;
                new_bill.total_cents = (int)total_long;
                strncpy(new_bill.departure, departure, 10);
                new_bill.departure[10] = '\0';

                bills[bill_count] = new_bill;
                bill_count++;
                if (!save_bills_all(bills, bill_count)) {
                    printf("Guest checked out, but the bill could not be created. Use Billing > Generate missing bill (if the bill file is damaged, contact the administrator).\n");
                } else {
                    printf("Guest checked out of room %d.\n", bookings[index].room_number);
                }
            }
        } else {
            printf("Guest checked out of room %d.\n", bookings[index].room_number);
        }
    }
}

/*
 * show_arrivals - Lists ACTIVE bookings with check-in == today.
 */
static void show_arrivals(void) {
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    Customer customers[MAX_CUSTOMERS];
    int customer_count = 0;

    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }
    if (!load_customers(customers, &customer_count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return;
    }

    char today_str[11];
    today_date(today_str, sizeof(today_str));

    printf("\n----- Today's Arrivals -----\n");
    printf("%-10.10s %-20.20s %-10s\n", "ID", "Guest Name", "Room");
    printf("--------------------------------------------\n");

    int found = 0;
    for (int i = 0; i < booking_count; i++) {
        if (bookings[i].status == BOOKING_ACTIVE &&
            strcmp(bookings[i].check_in, today_str) == 0) {
            int cust_index = find_customer(customers, customer_count, bookings[i].customer_id);
            const char *name = (cust_index != -1) ? customers[cust_index].name : "Unknown";
            char id_buf[16];
            snprintf(id_buf, sizeof(id_buf), "%d", bookings[i].booking_id);
            printf("%-10.10s %-20.20s %-10d\n",
                   id_buf, name, bookings[i].room_number);
            found = 1;
        }
    }

    if (!found) {
        printf("No arrivals today.\n");
    }
}

/*
 * show_current_guests - Lists CHECKED_IN bookings.
 */
static void show_current_guests(void) {
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    Customer customers[MAX_CUSTOMERS];
    int customer_count = 0;

    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }
    if (!load_customers(customers, &customer_count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return;
    }

    printf("\n----- Current Guests -----\n");
    printf("%-10.10s %-20.20s %-10s %-12s\n", "ID", "Guest Name", "Room", "Check-out");
    printf("----------------------------------------------------------------\n");

    int found = 0;
    for (int i = 0; i < booking_count; i++) {
        if (bookings[i].status == BOOKING_CHECKED_IN) {
            int cust_index = find_customer(customers, customer_count, bookings[i].customer_id);
            const char *name = (cust_index != -1) ? customers[cust_index].name : "Unknown";
            char id_buf[16];
            snprintf(id_buf, sizeof(id_buf), "%d", bookings[i].booking_id);
            printf("%-10.10s %-20.20s %-10d %-12s\n",
                   id_buf, name, bookings[i].room_number, bookings[i].check_out);
            found = 1;
        }
    }

    if (!found) {
        printf("No current guests.\n");
    }
}

/*
 * cancel_no_show_booking - Cancels an ACTIVE booking whose check-out date
 * has passed (a no-show). Lists matching bookings, confirms with YES,
 * sets BOOKING_CANCELLED, and saves bookings only (rooms are untouched
 * because a no-show was never checked in).
 */
static void cancel_no_show_booking(void) {
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    Customer customers[MAX_CUSTOMERS];
    int customer_count = 0;

    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }
    if (!load_customers(customers, &customer_count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return;
    }

    char today_str[11];
    int t_y, t_m, t_d;
    int co_y, co_m, co_d;
    today_date(today_str, sizeof(today_str));
    parse_date(today_str, &t_y, &t_m, &t_d);

    printf("\n----- No-Show Bookings (check-out passed) -----\n");
    printf("%-10.10s %-20.20s %-10s %-12s %-12s\n", "ID", "Guest Name", "Room", "Check-in", "Check-out");
    printf("----------------------------------------------------------------------\n");

    int found = 0;
    for (int i = 0; i < booking_count; i++) {
        if (bookings[i].status != BOOKING_ACTIVE) {
            continue;
        }
        parse_date(bookings[i].check_out, &co_y, &co_m, &co_d);
        if (days_between(t_y, t_m, t_d, co_y, co_m, co_d) > 0) {
            continue;
        }
        int cust_index = find_customer(customers, customer_count, bookings[i].customer_id);
        const char *name = (cust_index != -1) ? customers[cust_index].name : "Unknown";
        char id_buf[16];
        snprintf(id_buf, sizeof(id_buf), "%d", bookings[i].booking_id);
        printf("%-10.10s %-20.20s %-10d %-12s %-12s\n",
               id_buf, name, bookings[i].room_number,
               bookings[i].check_in, bookings[i].check_out);
        found = 1;
    }

    if (!found) {
        printf("No no-show bookings found.\n");
        return;
    }

    int booking_id;
    if (read_int("Enter booking ID to cancel: ", 1, 999999, &booking_id) == 0) {
        printf("Input stream closed.\n");
        return;
    }

    int index = find_booking(bookings, booking_count, booking_id);
    if (index == -1) {
        printf("Booking not found.\n");
        return;
    }
    if (bookings[index].status != BOOKING_ACTIVE) {
        printf("Booking is %s.\n", booking_status_text(bookings[index].status));
        return;
    }
    parse_date(bookings[index].check_out, &co_y, &co_m, &co_d);
    if (days_between(t_y, t_m, t_d, co_y, co_m, co_d) > 0) {
        printf("Check-out date %s has not passed. Not a no-show booking.\n",
               bookings[index].check_out);
        return;
    }

    printf("Type YES to confirm: ");
    char confirm[8];
    int rl = read_line(confirm, sizeof(confirm));
    if (rl == 0) {
        printf("Input stream closed.\n");
        return;
    }
    if (rl == -1) {
        printf("Input too long.\n");
        return;
    }
    if (strcmp(confirm, "YES") != 0) {
        printf("Cancellation cancelled.\n");
        return;
    }

    bookings[index].status = BOOKING_CANCELLED;

    if (!save_bookings_all(bookings, booking_count)) {
        printf("Failed to save cancellation.\n");
        return;
    }

    printf("Booking %d cancelled (no-show).\n", booking_id);
}
