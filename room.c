#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include "hotel.h"

/*
 * room.c - Module 4: Room Management (admin only)
 *
 * Purpose:
 *   Manages hotel rooms: add, view, edit, and delete. Accessible only
 *   after admin_login() succeeds. Room records persist in ROOM_FILE.
 *
 * Crash safety:
 *   save_rooms_all() writes to data/rooms.tmp first, checks every
 *   fprintf and fclose result, then rename()s the temp file over
 *   data/rooms.txt. If rename fails, rooms.txt is moved to rooms.bak
 *   as a safety copy, then tmp is renamed to rooms.txt. If that also
 *   fails, rooms.bak is moved back to rooms.txt and tmp is deleted.
 *   The original rooms.txt is never removed() directly.
 *
 * Money handling:
 *   Price is stored as int price_cents (cents as integer). No double,
 *   no %lf. File format: room_number|type|price_cents|status.
 *   Displayed with snprintf into a char buffer and %-12s.
 *
 * Quality rules:
 *   - Admin authentication required (admin_login returns 1)
 *   - Duplicate room numbers prevented
 *   - Occupied rooms cannot be edited or deleted
 *   - All inputs validated
 *   - File errors handled with perror and errno checks
 *   - Missing rooms file treated as "no rooms yet" (not an error)
 *   - Corrupted lines or > MAX_ROOMS records cause load_rooms() to
 *     return 0 (failure), and edit/delete refuse to save in that case
 *   - sscanf scanset used for parsing (not strtok)
 *   - Edit price: empty line keeps current value
 */

/* Forward declarations (internal to this module) */
static void display_room_menu(void);
static int room_number_exists(Room rooms[], int count, int room_number);
int save_rooms_all(Room rooms[], int count);
static int append_room(const Room *r);
static int status_is_occupied(int status);
static void add_room(void);
static void view_rooms(void);
static void edit_room(void);
static void delete_room(void);

/*
 * room_module - Room Management submenu.
 *
 * Called from admin_dashboard() after successful admin_login().
 * Does not call admin_login() itself.
 */
void room_module(void) {
    int choice;
    int running = 1;

    while (running) {
        display_room_menu();

        if (read_int("Enter your choice: ", 1, 5, &choice) == 0) {
            printf("Input stream closed. Returning to main menu...\n");
            running = 0;
            continue;
        }

        switch (choice) {
            case ROOM_MENU_ADD:
                add_room();
                break;
            case ROOM_MENU_VIEW:
                view_rooms();
                break;
            case ROOM_MENU_EDIT:
                edit_room();
                break;
            case ROOM_MENU_DELETE:
                delete_room();
                break;
            case ROOM_MENU_BACK:
                running = 0;
                printf("Returning to admin panel...\n");
                break;
            default:
                printf("Invalid option. Please choose 1-5.\n");
                break;
        }
    }
}

/*
 * display_room_menu - Prints the room management submenu options.
 */
static void display_room_menu(void) {
    printf("\n----------- ROOM MANAGEMENT ---------\n");
    printf("1. Add room\n");
    printf("2. View all rooms\n");
    printf("3. Edit room (type/price)\n");
    printf("4. Delete room\n");
    printf("5. Back to main menu\n");
    printf("-------------------------------------\n");
}

/*
 * room_status_text - Converts a room status code to a human-readable string.
 *
 * Parameters:
 *   status - room status code (ROOM_AVAILABLE, ROOM_OCCUPIED, ROOM_MAINTENANCE)
 *
 * Returns:
 *   Pointer to a static string: "Available", "Occupied", "Maintenance", or "Unknown".
 */
const char *room_status_text(int status) {
    switch (status) {
        case ROOM_AVAILABLE:  return "Available";
        case ROOM_OCCUPIED:   return "Occupied";
        case ROOM_MAINTENANCE: return "Maintenance";
        default:              return "Unknown";
    }
}

/*
 * add_room - Adds a new room to the hotel.
 *
 * Logic:
 *   1. Load all existing rooms from ROOM_FILE.
 *   2. Prompt for room number (positive integer).
 *   3. Check for duplicate room number -> reject if found.
 *   4. Prompt for room type (Single/Double/Suite) -> validate.
 *      Handle read_line returning 0 (EOF) and -1 (too long).
 *   5. Prompt for price per night in cents (positive) -> validate.
 *   6. Set status to ROOM_AVAILABLE.
 *   7. Append the new room record to ROOM_FILE.
 *
 * Uses append mode "a" so existing room records are preserved.
 */
static void add_room(void) {
    Room rooms[MAX_ROOMS];
    int count = 0;
    Room new_room;

    if (!load_rooms(rooms, &count)) {
        printf("Failed to load room records.\n");
        return;
    }

    if (count >= MAX_ROOMS) {
        printf("Room capacity (%d) reached. Cannot add more rooms.\n", MAX_ROOMS);
        return;
    }

    /* ---- Room number ---- */
    int room_num;
    if (read_int("Enter room number (1-9999): ", 1, 9999, &room_num) == 0) {
        printf("Input stream closed.\n");
        return;
    }
    new_room.room_number = room_num;

    /* Prevent duplicate room numbers */
    if (room_number_exists(rooms, count, new_room.room_number)) {
        printf("Room number %d already exists.\n", new_room.room_number);
        return;
    }

    /* ---- Room type ---- */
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
    strncpy(new_room.type, type_input, sizeof(new_room.type) - 1);
    new_room.type[sizeof(new_room.type) - 1] = '\0';

    /* ---- Price per night in cents ---- */
    int price_cents;
    if (read_int("Enter price per night (cents, e.g. 10000 for $100.00): ",
                 1, 999999, &price_cents) == 0) {
        printf("Input stream closed.\n");
        return;
    }
    new_room.price_cents = price_cents;

    /* New rooms are available by default */
    new_room.status = ROOM_AVAILABLE;

    /* ---- Save to file (append mode) ---- */
    if (append_room(&new_room)) {
        char price_buf[16];
        snprintf(price_buf, sizeof(price_buf), "$%d.%02d",
                 new_room.price_cents / 100, new_room.price_cents % 100);
        printf("Room %d added successfully (%s, %s/night, Available).\n",
               new_room.room_number, new_room.type, price_buf);
    } else {
        printf("Failed to save room to file.\n");
    }
}

/*
 * view_rooms - Displays all rooms in a formatted table.
 *
 * Loads rooms from ROOM_FILE and prints each room's number, type, price,
 * and status. Price is formatted with snprintf into a char buffer and
 * printed with %-12s for aligned columns. Status text comes from
 * room_status_text().
 */
static void view_rooms(void) {
    Room rooms[MAX_ROOMS];
    int count = 0;

    int load_ok = load_rooms(rooms, &count);
    if (!load_ok) {
        printf("Warning: some room records could not be loaded (corrupted file).\n");
    }

    if (count == 0) {
        printf("No rooms found.\n");
        return;
    }

    printf("\n%-10s %-12s %-12s %-10s\n",
           "Room No.", "Type", "Price/Night", "Status");
    printf("------------------------------------------------\n");

    for (int i = 0; i < count; i++) {
        char price_buf[16];
        snprintf(price_buf, sizeof(price_buf), "$%d.%02d",
                 rooms[i].price_cents / 100, rooms[i].price_cents % 100);
        printf("%-10d %-12s %-12s %-10s\n",
               rooms[i].room_number, rooms[i].type,
               price_buf, room_status_text(rooms[i].status));
    }
}

/*
 * edit_room - Edits an existing room's type and/or price.
 *
 * Logic:
 *   1. Load all rooms from ROOM_FILE. If load fails (corrupted file),
 *      refuse to save so corrupted lines are never erased.
 *   2. Prompt for room number to edit.
 *   3. Find the room via find_room(). If not found, report and return.
 *   4. If room status is ROOM_OCCUPIED, reject (occupied rooms cannot be edited).
 *   5. Prompt for new type (optional, Enter to keep current) -> validate.
 *      Handle read_line returning 0 (EOF) and -1 (too long).
 *   6. Prompt for new price (optional, empty line keeps current).
 *      Only validate when the user types something (1-999999 cents).
 *   7. Rewrite ROOM_FILE safely via save_rooms_all().
 *
 * Uses full-file rewrite through a temp file + rename for crash safety.
 */
static void edit_room(void) {
    Room rooms[MAX_ROOMS];
    int count = 0;

    int load_ok = load_rooms(rooms, &count);
    if (!load_ok) {
        printf("Failed to load room records (corrupted file). Edit aborted to protect data.\n");
        return;
    }

    if (count == 0) {
        printf("No rooms to edit.\n");
        return;
    }

    int room_num;
    if (read_int("Enter room number to edit: ", 1, 9999, &room_num) == 0) {
        printf("Input stream closed.\n");
        return;
    }

    /* Find the room index */
    int index = find_room(rooms, count, room_num);
    if (index == -1) {
        printf("Room %d not found.\n", room_num);
        return;
    }

    /* Occupied rooms cannot be edited */
    if (status_is_occupied(rooms[index].status)) {
        printf("Room %d is currently occupied and cannot be edited.\n", room_num);
        return;
    }

    printf("Editing Room %d (current type: %s, price: $%d.%02d)\n",
           rooms[index].room_number, rooms[index].type,
           rooms[index].price_cents / 100, rooms[index].price_cents % 100);

    /* ---- New type (optional) ---- */
    char type_input[TYPE_SIZE];
    printf("Enter new type (Single/Double/Suite) or press Enter to keep: ");
    int rl = read_line(type_input, sizeof(type_input));
    if (rl == 0) {
        printf("Input stream closed.\n");
        return;
    }
    if (rl == -1) {
        printf("Input too long.\n");
        return;
    }
    if (strlen(type_input) > 0) {
        normalize_room_type(type_input);
        if (!validate_room_type(type_input)) {
            printf("Invalid room type. Edit aborted.\n");
            return;
        }
        strncpy(rooms[index].type, type_input, sizeof(rooms[index].type) - 1);
        rooms[index].type[sizeof(rooms[index].type) - 1] = '\0';
    }

    /* ---- New price (optional, empty line keeps current) ---- */
    char price_input[LINE_SIZE];
    printf("Enter new price per night (cents) or press Enter to keep current: ");
    rl = read_line(price_input, sizeof(price_input));
    if (rl == 0) {
        printf("Input stream closed.\n");
        return;
    }
    if (rl == -1) {
        printf("Input too long.\n");
        return;
    }
    if (strlen(price_input) > 0) {
        char *endptr;
        errno = 0;
        long value = strtol(price_input, &endptr, 10);

        /* Validate: digits converted, no trailing garbage, in range */
        if (endptr == price_input || errno == ERANGE || value < 1 || value > 999999) {
            printf("Invalid price. Edit aborted.\n");
            return;
        }
        while (*endptr == ' ' || *endptr == '\t') {
            endptr++;
        }
        if (*endptr != '\0') {
            printf("Invalid price. Edit aborted.\n");
            return;
        }
        rooms[index].price_cents = (int)value;
    }

    /* ---- Save all rooms (crash-safe rewrite) ---- */
    if (save_rooms_all(rooms, count)) {
        printf("Room %d updated successfully.\n", room_num);
    } else {
        printf("Failed to save room changes.\n");
    }
}

/*
 * delete_room - Deletes an existing room.
 *
 * Logic:
 *   1. Load all rooms from ROOM_FILE. If load fails (corrupted file),
 *      refuse to save so corrupted lines are never erased.
 *   2. Prompt for room number to delete.
 *   3. Find the room via find_room(). If not found, report and return.
 *   4. If room status is ROOM_OCCUPIED, reject (occupied rooms cannot be deleted).
 *   5. Remove the room from the array (shift remaining rooms down).
 *   6. Rewrite ROOM_FILE safely via save_rooms_all().
 *
 * Note: Module 7 must also block deleting a room that has an active booking.
 */
static void delete_room(void) {
    Room rooms[MAX_ROOMS];
    int count = 0;

    int load_ok = load_rooms(rooms, &count);
    if (!load_ok) {
        printf("Failed to load room records (corrupted file). Delete aborted to protect data.\n");
        return;
    }

    if (count == 0) {
        printf("No rooms to delete.\n");
        return;
    }

    int room_num;
    if (read_int("Enter room number to delete: ", 1, 9999, &room_num) == 0) {
        printf("Input stream closed.\n");
        return;
    }

    /* Find the room */
    int index = find_room(rooms, count, room_num);
    if (index == -1) {
        printf("Room %d not found.\n", room_num);
        return;
    }

    /* Occupied rooms cannot be deleted */
    if (status_is_occupied(rooms[index].status)) {
        printf("Room %d is currently occupied and cannot be deleted.\n", room_num);
        return;
    }

    /* Check if room has an open booking */
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }
    if (room_has_any_booking(bookings, booking_count, room_num)) {
        printf("Cannot delete: room has booking records.\n");
        return;
    }

    /* Remove room by shifting all subsequent rooms down by one */
    for (int i = index; i < count - 1; i++) {
        rooms[i] = rooms[i + 1];
    }
    count--;

    /* Rewrite file without the deleted room (crash-safe) */
    if (save_rooms_all(rooms, count)) {
        printf("Room %d deleted successfully.\n", room_num);
    } else {
        printf("Failed to save changes after deletion.\n");
    }
}

/*
 * room_number_exists - Checks whether a room number is already in the array.
 *
 * Parameters:
 *   rooms - array of Room structs
 *   count - number of valid entries in the array
 *   room_number - the room number to look for
 *
 * Returns:
 *   1 if the room number exists, 0 otherwise.
 */
static int room_number_exists(Room rooms[], int count, int room_number) {
    for (int i = 0; i < count; i++) {
        if (rooms[i].room_number == room_number) {
            return 1;
        }
    }
    return 0;
}

/*
 * find_room - Finds the index of a room by room number.
 *
 * Parameters:
 *   rooms - array of Room structs
 *   count - number of valid entries in the array
 *   room_number - the room number to look for
 *
 * Returns:
 *   Index of the room in the array, or -1 if not found.
 */
int find_room(Room rooms[], int count, int room_number) {
    for (int i = 0; i < count; i++) {
        if (rooms[i].room_number == room_number) {
            return i;
        }
    }
    return -1;
}

/*
 * save_rooms_all - Writes all room records to ROOM_FILE crash-safely.
 *
 * Logic:
 *   1. Open data/rooms.tmp for writing.
 *   2. Write every room record, checking each fprintf result.
 *   3. Close the temp file, checking fclose result.
 *   4. Rename the temp file over data/rooms.txt.
 *      If rename fails (target exists), rename rooms.txt to rooms.bak
 *      as a safety copy, then rename tmp to rooms.txt.
 *      If that second rename also fails, rename rooms.bak back to
 *      rooms.txt, delete tmp, and return 0.
 *   5. On success, delete rooms.bak if it exists.
 *
 * The original rooms.txt is never remove()'d directly.
 *
 * Parameters:
 *   rooms - array of Room structs to write
 *   count - number of valid entries
 *
 * Returns:
 *   1 on success, 0 on failure.
 */
int save_rooms_all(Room rooms[], int count) {
    FILE *tmp = NULL;

    /* Step 0: Remove any stale rooms.bak (rooms.txt still intact here).
       On Windows remove() fails on read-only files; if so, perror and abort
       without touching rooms.txt. ENOENT is not an error - just skip. */
    if (remove("data/rooms.bak") != 0) {
        if (errno != ENOENT) {
            perror("Error removing stale rooms.bak");
            return 0;
        }
    }

    /* Step 1: Write to temp file first */
    tmp = fopen(ROOM_TMP_FILE, "w");
    if (tmp == NULL) {
        perror("Error opening temp room file");
        return 0;
    }

    /* Step 2: Write all records, checking each fprintf */
    for (int i = 0; i < count; i++) {
        int result = fprintf(tmp, "%d|%s|%d|%d\n",
                             rooms[i].room_number, rooms[i].type,
                             rooms[i].price_cents, rooms[i].status);
        if (result < 0) {
            perror("Error writing to temp room file");
            fclose(tmp);
            remove(ROOM_TMP_FILE);
            return 0;
        }
    }

    /* Step 3: Close temp file, checking result */
    if (fclose(tmp) != 0) {
        perror("Error closing temp room file");
        remove(ROOM_TMP_FILE);
        return 0;
    }
    tmp = NULL;

    /* Step 4: Rename temp over original */
    if (rename(ROOM_TMP_FILE, ROOM_FILE) != 0) {
        /* Windows: rename fails if target exists; move original to .bak first */
        if (rename(ROOM_FILE, "data/rooms.bak") != 0) {
            perror("Error moving rooms.txt to rooms.bak");
            remove(ROOM_TMP_FILE);
            return 0;
        }

        if (rename(ROOM_TMP_FILE, ROOM_FILE) != 0) {
            perror("Error renaming temp room file to rooms.txt");

            /* Restore original from .bak */
            if (rename("data/rooms.bak", ROOM_FILE) != 0) {
                perror("Error restoring rooms.txt from rooms.bak");
            }
            remove(ROOM_TMP_FILE);
            return 0;
        }

        /* Second rename succeeded; delete the .bak safety copy */
        remove("data/rooms.bak");
    }

    return 1;
}

/*
 * append_room - Appends a single room record to ROOM_FILE.
 *
 * Parameters:
 *   r - pointer to the Room struct to append
 *
 * Returns:
 *   1 on success, 0 on failure.
 *
 * Opens the file in append mode ("a") so existing records are preserved.
 */
static int append_room(const Room *r) {
    FILE *file;
    file = fopen(ROOM_FILE, "a");
    if (file == NULL) {
        perror("Error opening room file for appending");
        return 0;
    }

    int result = fprintf(file, "%d|%s|%d|%d\n",
                         r->room_number, r->type,
                         r->price_cents, r->status);
    if (result < 0) {
        perror("Error writing to room file");
        fclose(file);
        return 0;
    }

    if (fclose(file) != 0) {
        perror("Error closing room file");
        return 0;
    }

    return 1;
}

/*
 * load_rooms - Reads all room records from ROOM_FILE into an array.
 *
 * Parameters:
 *   rooms - output array (caller allocates MAX_ROOMS entries)
 *   count - output pointer; set to the number of records read
 *
 * Returns:
 *   1 on success.
 *   0 if the file could not be opened (other than ENOENT), OR if a
 *     corrupted line is found, OR if there are more than MAX_ROOMS
 *     records in the file. In the latter two cases a warning is
 *     printed so edit/delete refuse to save and protect the data.
 *
 * If the file does not exist (errno == ENOENT), count is set to 0 and
 * we return 1 (success, no rooms configured yet). SILENT - no perror
 * for ENOENT.
 *
 * Parsing: each line is read with fgets, then split with sscanf scanset:
 *   room_number|type|price_cents|status
 */
int load_rooms(Room rooms[], int *count) {
    FILE *file;
    char line[LINE_SIZE];
    int n = 0;
    int corrupted = 0;
    int line_no = 0;

    *count = 0;

    /* Recovery: if rooms.txt is missing but rooms.bak exists, restore it */
    file = fopen(ROOM_FILE, "r");
    if (file == NULL) {
        if (errno == ENOENT) {
            FILE *bak = fopen("data/rooms.bak", "r");
            if (bak != NULL) {
                fclose(bak);
                if (rename("data/rooms.bak", ROOM_FILE) == 0) {
                    printf("Recovered rooms.txt from backup.\n");
                    file = fopen(ROOM_FILE, "r");
                    if (file == NULL) {
                        perror(ROOM_FILE);
                        return 0;
                    }
                } else {
                    perror("Error restoring rooms.txt from backup");
                    return 0;
                }
            } else {
                /* File does not exist yet - not an error, no records, silent */
                *count = 0;
                return 1;
            }
        } else {
            perror(ROOM_FILE);
            return 0;
        }
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        line_no++;
        /* Skip empty lines */
        if (line[0] == '\n' || line[0] == '\0') {
            continue;
        }

        /* Check capacity before parsing */
        if (n >= MAX_ROOMS) {
            fprintf(stderr, "Warning: more than %d room records in file. Extra records ignored.\n", MAX_ROOMS);
            corrupted = 1;
            continue;
        }

        /* Parse pipe-delimited fields using sscanf scanset */
        int fields = sscanf(line, "%d|%15[^|]|%d|%d",
                            &rooms[n].room_number, rooms[n].type,
                            &rooms[n].price_cents, &rooms[n].status);

        if (fields < 4) {
            fprintf(stderr, "Warning: corrupted record at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        n++;
    }

    if (fclose(file) != 0) {
        perror("Error closing room file");
        return 0;
    }

    if (corrupted) {
        *count = n;
        return 0;   /* Distinct failure code: data may be incomplete */
    }

    *count = n;
    return 1;
}

/*
 * room_is_available - Returns 1 if the room status is Available.
 *
 * Parameters:
 *   r - pointer to the Room struct
 *
 * Returns:
 *   1 if status is ROOM_AVAILABLE, 0 otherwise.
 */
int room_is_available(const Room *r) {
    return (r != NULL && r->status == ROOM_AVAILABLE);
}

/*
 * validate_room_type - Checks that a room type string is valid.
 *
 * Valid types: "Single", "Double", "Suite" (case-insensitive after
 * normalization).
 *
 * Returns:
 *   1 if valid, 0 otherwise.
 */
int validate_room_type(const char *type) {
    if (type == NULL || strlen(type) == 0) {
        return 0;
    }
    return (strcmp(type, "Single") == 0 ||
            strcmp(type, "Double") == 0 ||
            strcmp(type, "Suite") == 0);
}

/*
 * status_is_occupied - Checks whether a room status means the room is occupied.
 *
 * Parameters:
 *   status - room status code
 *
 * Returns:
 *   1 if the room is occupied (ROOM_OCCUPIED), 0 otherwise.
 */
static int status_is_occupied(int status) {
    return (status == ROOM_OCCUPIED);
}

/*
 * normalize_room_type - Converts the first character of a room type to
 * uppercase and the rest to lowercase, so "single", "SINGLE", "Single"
 * all become "Single".
 */
void normalize_room_type(char *type) {
    if (type == NULL || strlen(type) == 0) {
        return;
    }
    type[0] = (char)toupper((unsigned char)type[0]);
    for (size_t i = 1; type[i] != '\0'; i++) {
        type[i] = (char)tolower((unsigned char)type[i]);
    }
}
