#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hotel.h"

/*
 * availability.c - Module 5: Room Availability Checking
 *
 * Purpose:
 *   Lets customers and staff see which rooms are free. NO admin login
 *   is needed.
 *
 * Features:
 *   1. Show all available rooms (status == Available)
 *   2. Filter by room type (Single/Double/Suite)
 *   3. Filter by maximum price per night (input in cents)
 *   4. Check one specific room number: Available / Occupied / Maintenance / Not found
 *   5. Summary count: total, available, occupied, maintenance
 *
 * Dates (for Modules 7 and 9):
 *   Uses parse_date() and days_between() from dates.c.
 *   Module 7 will extend availability to check date-range overlap
 *   with existing bookings.
 */

/* Forward declarations (internal to this module) */
static void display_availability_menu(void);
static void show_available_rooms(void);
static void filter_by_type(void);
static void filter_by_max_price(void);
static void check_specific_room(void);
static void show_summary(void);

/*
 * availability_module - Entry point for the Room Availability module.
 *
 * No admin authentication is required. Displays a submenu and loops
 * until the user chooses to go back to the main menu.
 */
void availability_module(void) {
    int choice;
    int running = 1;

    while (running) {
        display_availability_menu();

        if (read_int("Enter your choice: ", 1, 6, &choice) == 0) {
            printf("Input stream closed. Returning to main menu...\n");
            running = 0;
            continue;
        }

        switch (choice) {
            case 1:
                show_available_rooms();
                break;
            case 2:
                filter_by_type();
                break;
            case 3:
                filter_by_max_price();
                break;
            case 4:
                check_specific_room();
                break;
            case 5:
                show_summary();
                break;
            case 6:
                running = 0;
                printf("Returning to main menu...\n");
                break;
            default:
                printf("Invalid option. Please choose 1-6.\n");
                break;
        }
    }
}

/*
 * display_availability_menu - Prints the availability submenu options.
 */
static void display_availability_menu(void) {
    printf("\n-------- ROOM AVAILABILITY --------\n");
    printf("1. Show all available rooms\n");
    printf("2. Filter by room type\n");
    printf("3. Filter by maximum price\n");
    printf("4. Check a specific room\n");
    printf("5. Summary count\n");
    printf("6. Back to main menu\n");
    printf("------------------------------------\n");
}

/*
 * show_available_rooms - Lists all rooms with status == Available.
 *
 * Reuses load_rooms() from Module 4 and room_is_available() from Module 4.
 * Price is formatted into a buffer with snprintf for aligned columns.
 */
static void show_available_rooms(void) {
    Room rooms[MAX_ROOMS];
    int count = 0;

    if (!load_rooms(rooms, &count)) {
        printf("Failed to load room records.\n");
        return;
    }

    if (count == 0) {
        printf("No rooms found.\n");
        return;
    }

    int found = 0;
    printf("\n%-10s %-12s %-12s %-14s\n",
           "Room No.", "Type", "Price/Night", "Status");
    printf("------------------------------------------------\n");

    for (int i = 0; i < count; i++) {
        if (room_is_available(&rooms[i])) {
            char price_buf[16];
            snprintf(price_buf, sizeof(price_buf), "$%d.%02d",
                     rooms[i].price_cents / 100, rooms[i].price_cents % 100);
            printf("%-10d %-12s %-12s %-10s\n",
                   rooms[i].room_number, rooms[i].type,
                   price_buf, room_status_text(rooms[i].status));
            found = 1;
        }
    }

    if (!found) {
        printf("No available rooms.\n");
    }
}

/*
 * filter_by_type - Shows available rooms matching a given room type.
 *
 * The user enters a type (Single/Double/Suite). Input is normalized
 * (first letter uppercase, rest lowercase) before validation.
 *
 * read_line return values:
 *   1  = ok (line read)
 *   0  = EOF (input stream closed)
 *  -1  = too long (buffer overflow prevented)
 */
static void filter_by_type(void) {
    Room rooms[MAX_ROOMS];
    int count = 0;

    if (!load_rooms(rooms, &count)) {
        printf("Failed to load room records.\n");
        return;
    }

    if (count == 0) {
        printf("No rooms found.\n");
        return;
    }

    char type_input[TYPE_SIZE];
    printf("Enter room type (Single/Double/Suite): ");
    int rl = read_line(type_input, sizeof(type_input));
    if (rl == 0) {
        printf("Input stream closed.\n");
        return;
    }
    if (rl == -1) {
        printf("Input too long.\n");
        return;
    }
    if (strlen(type_input) == 0) {
        printf("Room type is required.\n");
        return;
    }
    normalize_room_type(type_input);
    if (!validate_room_type(type_input)) {
        printf("Invalid room type. Must be Single, Double, or Suite.\n");
        return;
    }

    int found = 0;
    printf("\nAvailable %s rooms:\n", type_input);
    printf("%-10s %-12s\n", "Room No.", "Price/Night");
    printf("----------------------------\n");

    for (int i = 0; i < count; i++) {
        if (room_is_available(&rooms[i]) && strcmp(rooms[i].type, type_input) == 0) {
            char price_buf[16];
            snprintf(price_buf, sizeof(price_buf), "$%d.%02d",
                     rooms[i].price_cents / 100, rooms[i].price_cents % 100);
            printf("%-10d %-12s\n",
                   rooms[i].room_number,
                   price_buf);
            found = 1;
        }
    }

    if (!found) {
        printf("No available %s rooms.\n", type_input);
    }
}

/*
 * filter_by_max_price - Shows available rooms at or below a max price.
 *
 * Price is entered in cents (e.g. 15000 for $150.00). Only available
 * rooms with price_cents <= max_cents are shown.
 */
static void filter_by_max_price(void) {
    Room rooms[MAX_ROOMS];
    int count = 0;

    if (!load_rooms(rooms, &count)) {
        printf("Failed to load room records.\n");
        return;
    }

    if (count == 0) {
        printf("No rooms found.\n");
        return;
    }

    int max_cents;
    if (read_int("Enter maximum price per night (cents): ", 1, 999999, &max_cents) == 0) {
        printf("Input stream closed.\n");
        return;
    }

    int found = 0;
    char max_price_buf[16];
    snprintf(max_price_buf, sizeof(max_price_buf), "$%d.%02d",
             max_cents / 100, max_cents % 100);
    printf("\nAvailable rooms up to %s/night:\n", max_price_buf);
    printf("%-10s %-12s %-12s %-14s\n",
           "Room No.", "Type", "Price/Night", "Status");
    printf("------------------------------------------------\n");

    for (int i = 0; i < count; i++) {
        if (room_is_available(&rooms[i]) && rooms[i].price_cents <= max_cents) {
            char price_buf[16];
            snprintf(price_buf, sizeof(price_buf), "$%d.%02d",
                     rooms[i].price_cents / 100, rooms[i].price_cents % 100);
            printf("%-10d %-12s %-12s %-10s\n",
                   rooms[i].room_number, rooms[i].type,
                   price_buf, room_status_text(rooms[i].status));
            found = 1;
        }
    }

    if (!found) {
        printf("No available rooms at or below %s/night.\n", max_price_buf);
    }
}

/*
 * check_specific_room - Looks up one room number and reports its status.
 *
 * Uses find_room() from Module 4 to locate the room, then reports
 * Available / Occupied / Maintenance / Not found.
 */
static void check_specific_room(void) {
    Room rooms[MAX_ROOMS];
    int count = 0;

    if (!load_rooms(rooms, &count)) {
        printf("Failed to load room records.\n");
        return;
    }

    if (count == 0) {
        printf("No rooms found.\n");
        return;
    }

    int room_num;
    if (read_int("Enter room number: ", 1, 9999, &room_num) == 0) {
        printf("Input stream closed.\n");
        return;
    }

    int index = find_room(rooms, count, room_num);
    if (index == -1) {
        printf("Room %d not found.\n", room_num);
        return;
    }

    const char *status_str = room_status_text(rooms[index].status);

    char price_buf[16];
    snprintf(price_buf, sizeof(price_buf), "$%d.%02d",
             rooms[index].price_cents / 100, rooms[index].price_cents % 100);

    printf("Room %d: %s (%s, %s/night)\n",
           rooms[index].room_number, status_str,
           rooms[index].type, price_buf);
}

/*
 * show_summary - Prints counts of total, available, occupied, maintenance rooms.
 */
static void show_summary(void) {
    Room rooms[MAX_ROOMS];
    int count = 0;

    if (!load_rooms(rooms, &count)) {
        printf("Failed to load room records.\n");
        return;
    }

    if (count == 0) {
        printf("No rooms found.\n");
        return;
    }

    int total = count;
    int available = 0;
    int occupied = 0;
    int maintenance = 0;

    for (int i = 0; i < count; i++) {
        switch (rooms[i].status) {
            case ROOM_AVAILABLE:  available++; break;
            case ROOM_OCCUPIED:   occupied++; break;
            case ROOM_MAINTENANCE: maintenance++; break;
        }
    }

    printf("\n----- Room Summary -----\n");
    printf("Total rooms:    %d\n", total);
    printf("Available:      %d\n", available);
    printf("Occupied:       %d\n", occupied);
    printf("Maintenance:    %d\n", maintenance);
    printf("------------------------\n");
}
