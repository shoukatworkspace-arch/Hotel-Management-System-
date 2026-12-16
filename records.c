#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hotel.h"

/*
 * records.c - Module 6: Customer Record Management (admin only)
 *
 * Purpose:
 *   Lets an authenticated admin manage customer records: view all,
 *   view one by ID, deactivate, reactivate, and delete. Never prints
 *   passwords. Called from admin_dashboard() option 2.
 *
 * Quality rules:
 *   - No admin_login() here (called by admin_dashboard() first)
 *   - IDs stored uppercase
 *   - Safe temp-file save with bak/recovery pattern
 *   - No globals, static helpers
 *   - sscanf scanset parsing
 */

/* Forward declarations (internal to this module) */
static void display_records_menu(void);
static void view_all_customers(void);
static void view_one_customer(void);
static void deactivate_customer(void);
static void reactivate_customer(void);
static void delete_customer(void);

/* Helper: read and validate a customer ID from the user.
   Returns 1 on success (id filled), 0 on cancel (EOF, too long, or empty).
   Prints the appropriate message inside. */
int ask_customer_id(char *id, size_t size, const char *prompt) {
    printf("%s", prompt);
    int rl = read_line(id, size);
    if (rl == 0) {
        printf("Input stream closed.\n");
        return 0;
    }
    if (rl == -1) {
        printf("Input too long.\n");
        return 0;
    }
    if (strlen(id) == 0) {
        printf("Customer ID is required.\n");
        return 0;
    }
    to_uppercase(id);
    return 1;
}

/*
 * customer_records_module - Entry point for Customer Record Management.
 *
 * Called from admin_dashboard() after successful admin_login().
 * Does not call admin_login() itself.
 */
void customer_records_module(void) {
    int choice;
    int running = 1;

    while (running) {
        display_records_menu();

        if (read_int("Enter your choice: ", 1, 7, &choice) == 0) {
            printf("Input stream closed. Returning to admin panel...\n");
            running = 0;
            continue;
        }

        switch (choice) {
            case 1:
                view_all_customers();
                break;
            case 2:
                view_one_customer();
                break;
            case 3:
                deactivate_customer();
                break;
            case 4:
                reactivate_customer();
                break;
            case 5:
                delete_customer();
                break;
            case 6:
                customer_search_module();
                break;
            case 7:
                running = 0;
                printf("Returning to admin panel...\n");
                break;
            default:
                printf("Invalid option. Please choose 1-7.\n");
                break;
        }
    }
}

/*
 * display_records_menu - Prints the customer records submenu options.
 */
static void display_records_menu(void) {
    printf("\n--------- CUSTOMER RECORDS ---------\n");
    printf("1. View all customers\n");
    printf("2. View one customer by ID\n");
    printf("3. Deactivate a customer\n");
    printf("4. Reactivate a customer\n");
    printf("5. Delete a customer\n");
    printf("6. Search and update customers\n");
    printf("7. Back to admin panel\n");
    printf("------------------------------------\n");
}

/*
 * view_all_customers - Lists all customers (ID, name, phone, status).
 * Never prints passwords. Uses snprintf buffers and %-Ns columns.
 * If load fails, still shows valid records with a warning.
 */
static void view_all_customers(void) {
    Customer customers[MAX_CUSTOMERS];
    int count = 0;

    int load_ok = load_customers(customers, &count);
    if (!load_ok) {
        printf("Warning: customer file has damaged lines. Showing valid records only.\n");
    }

    if (count == 0) {
        printf("No customers found.\n");
        return;
    }

    printf("\n%-10.10s %-20.20s %-16.16s %-10s\n", "ID", "Name", "Phone", "Status");
    printf("------------------------------------------------------------\n");

    for (int i = 0; i < count; i++) {
        const char *status = customers[i].is_active ? "Active" : "Inactive";
        printf("%-10.10s %-20.20s %-16.16s %-10s\n",
               customers[i].id, customers[i].name,
               customers[i].phone, status);
    }
}

/*
 * view_one_customer - Looks up one customer by ID and displays details.
 * Never prints the password.
 */
static void view_one_customer(void) {
    Customer customers[MAX_CUSTOMERS];
    int count = 0;

    if (!load_customers(customers, &count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return;
    }

    if (count == 0) {
        printf("No customers found.\n");
        return;
    }

    char id[ID_SIZE];
    if (ask_customer_id(id, sizeof(id), "Enter customer ID: ") != 1) {
        return;
    }

    int index = find_customer(customers, count, id);
    if (index == -1) {
        printf("Customer %s not found.\n", id);
        return;
    }

    const char *status = customers[index].is_active ? "Active" : "Inactive";
    printf("\nID:      %s\n", customers[index].id);
    printf("Name:    %s\n", customers[index].name);
    printf("Phone:   %s\n", customers[index].phone);
    printf("Status:  %s\n", status);
}

/*
 * deactivate_customer - Sets is_active = 0 for a customer.
 */
static void deactivate_customer(void) {
    Customer customers[MAX_CUSTOMERS];
    int count = 0;

    if (!load_customers(customers, &count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return;
    }

    if (count == 0) {
        printf("No customers to deactivate.\n");
        return;
    }

    char id[ID_SIZE];
    if (ask_customer_id(id, sizeof(id), "Enter customer ID to deactivate: ") != 1) {
        return;
    }

    int index = find_customer(customers, count, id);
    if (index == -1) {
        printf("Customer %s not found.\n", id);
        return;
    }

    if (customers[index].is_active == 0) {
        printf("Customer %s is already inactive.\n", id);
        return;
    }

    /* Check if customer has an open booking - deactivation allowed but warn */
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }
    if (customer_has_any_booking(bookings, booking_count, id)) {
        printf("Cannot delete: customer has booking records. Deactivate the account instead.\n");
        return;
    }

    customers[index].is_active = 0;

    if (save_customers_all(customers, count)) {
        printf("Customer %s deactivated.\n", id);
    } else {
        printf("Failed to save changes.\n");
    }
}

/*
 * reactivate_customer - Sets is_active = 1 for a customer.
 */
static void reactivate_customer(void) {
    Customer customers[MAX_CUSTOMERS];
    int count = 0;

    if (!load_customers(customers, &count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return;
    }

    if (count == 0) {
        printf("No customers to reactivate.\n");
        return;
    }

    char id[ID_SIZE];
    if (ask_customer_id(id, sizeof(id), "Enter customer ID to reactivate: ") != 1) {
        return;
    }

    int index = find_customer(customers, count, id);
    if (index == -1) {
        printf("Customer %s not found.\n", id);
        return;
    }

    if (customers[index].is_active == 1) {
        printf("Customer %s is already active.\n", id);
        return;
    }

    customers[index].is_active = 1;

    if (save_customers_all(customers, count)) {
        printf("Customer %s reactivated.\n", id);
    } else {
        printf("Failed to save changes.\n");
    }
}

/*
 * delete_customer - Removes a customer record.
 * Blocked if the customer has an open booking.
 */
static void delete_customer(void) {
    Customer customers[MAX_CUSTOMERS];
    int count = 0;

    if (!load_customers(customers, &count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return;
    }

    if (count == 0) {
        printf("No customers to delete.\n");
        return;
    }

    char id[ID_SIZE];
    if (ask_customer_id(id, sizeof(id), "Enter customer ID to delete: ") != 1) {
        return;
    }

    int index = find_customer(customers, count, id);
    if (index == -1) {
        printf("Customer %s not found.\n", id);
        return;
    }

    /* Check if customer has any booking record */
    Booking bookings[MAX_BOOKINGS];
    int booking_count = 0;
    if (!load_bookings(bookings, MAX_BOOKINGS, &booking_count)) {
        printf("Booking file is damaged. Please contact the administrator.\n");
        return;
    }
    if (customer_has_any_booking(bookings, booking_count, id)) {
        printf("Cannot delete: customer has booking records. Deactivate the account instead.\n");
        return;
    }

    char confirm[8];
    printf("Type YES to confirm: ");
    if (read_line(confirm, sizeof(confirm)) == 0) {
        printf("Input stream closed.\n");
        return;
    }
    if (strcmp(confirm, "YES") != 0) {
        printf("Delete cancelled.\n");
        return;
    }

    /* Shift all subsequent records down by one */
    for (int i = index; i < count - 1; i++) {
        customers[i] = customers[i + 1];
    }
    count--;

    if (save_customers_all(customers, count)) {
        printf("Customer %s deleted.\n", id);
    } else {
        printf("Failed to save changes after deletion.\n");
    }
}
