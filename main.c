#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hotel.h"

/*
 * Function prototypes. Declaring them here lets main() call them
 * before they are defined lower in this file.
 */
void display_main_menu(void);
int get_menu_choice(int min, int max);
void clear_input_buffer(void);
void pause_program(void);
void customer_portal_module(void);
void admin_dashboard(void);
void room_module(void);

/*
 * main - Entry point of the Hotel Management System.
 *
 * Logic:
 *   1. Print a welcome banner.
 *   2. Repeat:
 *        a. Show the main menu.
 *        b. Read and validate the user's choice (1 - 6).
 *        c. Switch on the choice and call the matching module.
 *        d. If choice == 6, stop the loop and exit.
 *   3. Print a goodbye message and return 0.
 *
 * The loop uses a flag variable `running` instead of `while(1)`
 * so the exit condition is explicit and easy to follow.
 */
int main(void) {
    int choice;
    int running = 1;   /* Loop control flag: 1 = keep running, 0 = stop */

    printf("========================================\n");
    printf("      HOTEL MANAGEMENT SYSTEM\n");
    printf("========================================\n\n");

    while (running) {
        display_main_menu();           /* Step 2a: show options            */
        choice = get_menu_choice(1, MENU_EXIT);  /* Step 2b: read + validate choice */

        switch (choice) {              /* Step 2c: dispatch to a module    */
            case 1:
                admin_dashboard();
                break;
            case 2:
                customer_portal_module();
                break;
            case 3:
                availability_module();
                break;
            case MENU_EXIT:            /* case 4: stop the program         */
                running = 0;
                printf("\nThank you for using the Hotel Management System. Goodbye!\n");
                break;
            default:
                /* Should never be reached because get_menu_choice validates */
                printf("\nInvalid option. Please try again.\n");
                break;
        }

        /* Pause so the user can read the output before the menu reappears */
        if (running && choice != MENU_EXIT) {
            pause_program();
        }
    }

    return 0;   /* Successful program termination */
}

/*
 * display_main_menu - Prints the numbered list of options.
 *
 * Takes no parameters and returns nothing (void).
 * It is a pure output function: no input, no calculation, no file access.
 */
void display_main_menu(void) {
    printf("\n---------------- MAIN MENU ----------------\n");
    printf("1. Admin Panel\n");
    printf("2. Customer Portal\n");
    printf("3. Room Availability\n");
    printf("4. Exit\n");
    printf("-------------------------------------------\n");
}

/*
 * get_menu_choice - Reads and validates a menu choice using read_int.
 *
 * Parameters:
 *   min - smallest allowed choice (inclusive)
 *   max - largest allowed choice (inclusive)
 *
 * Returns:
 *   A valid integer between min and max, or MENU_EXIT on EOF.
 */
int get_menu_choice(int min, int max) {
    int choice;
    if (read_int("Enter your choice: ", min, max, &choice) == 0) {
        return MENU_EXIT;   /* EOF -> treat as exit */
    }
    return choice;
}

/*
 * clear_input_buffer - Discards everything left in stdin up to and including
 * the newline character. Prevents leftover characters from being read as the
 * next input. Essential for robust, beginner-friendly input handling.
 */
void clear_input_buffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {
        /* discard characters */
    }
}

/*
 * pause_program - Waits for the user to press Enter before continuing.
 *
 * Gives the user time to read module output before the menu is redrawn.
 * Uses getchar() after clearing any leftover newline in the buffer.
 */
void pause_program(void) {
    printf("\nPress Enter to return to the main menu...");
    clear_input_buffer();
    getchar();
}
