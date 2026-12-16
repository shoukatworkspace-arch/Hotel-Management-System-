#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "hotel.h"

/*
 * admin.c - Module 2: Admin Authentication
 *
 * Purpose:
 *   Authenticates an administrator before allowing access to admin-only
 *   modules (Room Management, etc.). Credentials are stored in ADMIN_FILE
 *   as pipe-delimited records: username|password
 *
 * Quality rules:
 *   - Maximum login attempts (MAX_ATTEMPTS) before lockout
 *   - File opening errors handled with perror
 *   - Missing admin file treated as "no admins configured" (not a crash)
 *   - Input read with fgets/strtol (no scanf)
 *   - sscanf scanset used for parsing (not strtok)
 */

/*
 * Admin credential record.
 */
typedef struct {
    char username[NAME_SIZE];
    char password[PASS_SIZE];
} Admin;

/* Forward declarations */
static int load_admins(Admin admins[], int *count);
int admin_login(void);

/*
 * admin_dashboard - Entry point for the admin panel.
 *
 * Calls admin_login() once. If it returns 0, access is denied.
 * Then shows a submenu: Room Management, Customer Records, Reports, Back.
 */
void admin_dashboard(void) {
    if (!admin_login()) {
        printf("Access denied. Admin panel requires authentication.\n");
        return;
    }

    int choice;
    int running = 1;

    while (running) {
        printf("\n------------ ADMIN PANEL ------------\n");
        printf("1. Room Management\n");
        printf("2. Customer Records\n");
        printf("3. Check-in / Check-out\n");
        printf("4. Billing and Payments\n");
        printf("5. Reports\n");
        printf("6. Back to main menu\n");
        printf("-------------------------------------\n");

        if (read_int("Enter your choice: ", 1, 6, &choice) == 0) {
            printf("Input stream closed. Returning to main menu...\n");
            running = 0;
            continue;
        }

        switch (choice) {
            case 1:
                room_module();
                break;
            case 2:
                customer_records_module();
                break;
            case 3:
                checkinout_module();
                break;
            case 4:
                billing_module();
                break;
            case 5:
                reports_module();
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
 * admin_login - Authenticates an administrator.
 *
 * Logic:
 *   1. Load all admin credentials from ADMIN_FILE into a local array.
 *   2. If no credentials exist, report error and return 0.
 *   3. Repeat up to MAX_ATTEMPTS times:
 *        a. Prompt for username and password.
 *        b. Compare against each loaded admin record.
 *        c. If match found, return 1 (success).
 *   4. If all attempts exhausted, return 0 (failure).
 *
 * Returns:
 *   1 if authentication succeeded, 0 otherwise.
 */
int admin_login(void) {
    Admin admins[MAX_CUSTOMERS];   /* Reuse capacity constant */
    int count = 0;
    int attempt;

    if (!load_admins(admins, &count)) {
        printf("Admin authentication error: could not read admin file.\n");
        return 0;
    }

    if (count == 0) {
        printf("No admin accounts configured. Contact system administrator.\n");
        return 0;
    }

    for (attempt = 1; attempt <= MAX_ATTEMPTS; attempt++) {
        char username[NAME_SIZE];
        char password[PASS_SIZE];

        printf("\nAdmin Login (attempt %d of %d)\n", attempt, MAX_ATTEMPTS);

        printf("Username: ");
        if (read_line(username, sizeof(username)) == 0 || strlen(username) == 0) {
            printf("Username is required.\n");
            continue;
        }

        printf("Password: ");
        if (read_line(password, sizeof(password)) == 0 || strlen(password) == 0) {
            printf("Password is required.\n");
            continue;
        }

        /* Linear search for matching username + password */
        for (int i = 0; i < count; i++) {
            if (strcmp(admins[i].username, username) == 0 &&
                strcmp(admins[i].password, password) == 0) {
                return 1;   /* Success */
            }
        }

        printf("Invalid username or password.\n");
    }

    printf("Maximum login attempts reached. Access denied.\n");
    return 0;
}

/*
 * load_admins - Reads all admin credentials from the data file into an array.
 *
 * Parameters:
 *   admins - output array (caller allocates MAX_CUSTOMERS entries)
 *   count  - output pointer; set to the number of records read
 *
 * Returns:
 *   1 on success, 0 if the file could not be opened (other than ENOENT).
 *
 * If the file does not exist (errno == ENOENT), count is set to 0 and we
 * return 1 (success, no admins configured yet).
 *
 * Parsing: each line is read with fgets, then split with sscanf scanset:
 *   username|password
 */
int load_admins(Admin admins[], int *count) {
    FILE *file;
    char line[LINE_SIZE];
    int n = 0;
    int line_no = 0;

    *count = 0;

    file = fopen(ADMIN_FILE, "r");
    if (file == NULL) {
        if (errno == ENOENT) {
            /* File does not exist yet - not an error */
            return 1;
        }
        perror("Error opening admin file");
        return 0;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        line_no++;
        /* Skip empty lines */
        if (line[0] == '\n' || line[0] == '\0') {
            continue;
        }

        if (n >= MAX_CUSTOMERS) {
            break;
        }

        /* Parse pipe-delimited fields using sscanf scanset */
        int fields = sscanf(line, "%49[^|]|%29[^\n]",
                            admins[n].username, admins[n].password);

        if (fields < 2) {
            fprintf(stderr, "Warning: corrupted record at line %d skipped.\n", line_no);
            continue;
        }

        n++;
    }

    if (fclose(file) != 0) {
        perror("Error closing admin file");
        return 0;
    }

    *count = n;
    return 1;
}
