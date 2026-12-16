#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include "hotel.h"

/*
 * customer.c - Module 3: Customer Registration & Login
 *
 * Purpose:
 *   Lets a new customer create an account (registration) and lets an
 *   existing customer sign in (login). All customer records are stored
 *   persistently in CUSTOMER_FILE so accounts survive program restarts.
 *
 * Quality rules enforced:
 *   - Duplicate customer IDs are rejected.
 *   - All input is read with fgets/strtol (no scanf buffer overflow).
 *   - Every fopen result is checked for NULL (file error handling).
 *   - Name, phone, ID, and password are validated before saving.
 *   - Records are appended to the file, so previous data is preserved.
 */

/* Forward declarations (internal to this module) */
static int save_customer(const Customer *c);
int load_customers(Customer customers[], int *count);
static int validate_customer_id(const char *id);
int validate_name(const char *name);
int validate_phone(const char *phone);
int validate_password(const char *pwd);
void to_uppercase(char *s);

/* Registration and login */
void customer_register(void);
int customer_login(char *customer_id_out, int id_size);

/*
 * customer_register - Creates a new customer account.
 *
 * Logic:
 *   1. Prompt for and read customer ID, name, phone, password.
 *   2. Validate each field (non-empty, correct format, length limits).
 *   3. Load all records and check if the ID already exists -> reject duplicates.
 *   4. If all checks pass, build a Customer struct and append it to the file.
 *   5. Report success or failure to the user.
 *
 * Uses local variables and passes the Customer struct by pointer to save_customer.
 */
void customer_register(void) {
    Customer c;
    Customer customers_tmp[MAX_CUSTOMERS];
    int tmp_count = 0;
    int i;
    char buf[LINE_SIZE];

    printf("\n----- Customer Registration -----\n");

    /* ---- Customer ID ---- */
    printf("Enter customer ID (max %d chars): ", ID_SIZE - 1);
    if (read_line(buf, sizeof(buf)) == 0) {
        printf("Registration cancelled.\n");
        return;
    }
    if (strlen(buf) == 0) {
        printf("Registration failed: customer ID is required.\n");
        return;
    }
    if (strlen(buf) >= ID_SIZE) {
        printf("Registration failed: customer ID too long.\n");
        return;
    }
    strncpy(c.id, buf, sizeof(c.id) - 1);
    c.id[sizeof(c.id) - 1] = '\0';
    to_uppercase(c.id);
    if (!validate_customer_id(c.id)) {
        printf("Registration failed: invalid customer ID.\n");
        return;
    }

    /* Load records to check for duplicates */
    if (!load_customers(customers_tmp, &tmp_count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return;
    }

    /* Prevent duplicate customer IDs */
    for (i = 0; i < tmp_count; i++) {
        if (strcmp(customers_tmp[i].id, c.id) == 0) {
            printf("Registration failed: customer ID '%s' already exists.\n", c.id);
            return;
        }
    }

    /* ---- Name ---- */
    printf("Enter full name (max %d chars): ", NAME_SIZE - 1);
    if (read_line(buf, sizeof(buf)) == 0) {
        printf("Registration cancelled.\n");
        return;
    }
    if (strlen(buf) == 0) {
        printf("Registration failed: name is required.\n");
        return;
    }
    if (!validate_name(buf)) {
        printf("Registration failed: invalid name (letters and spaces only).\n");
        return;
    }
    strncpy(c.name, buf, sizeof(c.name) - 1);
    c.name[sizeof(c.name) - 1] = '\0';

    /* ---- Phone ---- */
    printf("Enter phone number (max %d chars): ", PHONE_SIZE - 1);
    if (read_line(buf, sizeof(buf)) == 0) {
        printf("Registration cancelled.\n");
        return;
    }
    if (strlen(buf) == 0) {
        printf("Registration failed: phone is required.\n");
        return;
    }
    if (!validate_phone(buf)) {
        printf("Registration failed: invalid phone number (digits, optional leading +).\n");
        return;
    }
    strncpy(c.phone, buf, sizeof(c.phone) - 1);
    c.phone[sizeof(c.phone) - 1] = '\0';

    /* ---- Password ---- */
    printf("Enter password (max %d chars): ", PASS_SIZE - 1);
    if (read_line(buf, sizeof(buf)) == 0) {
        printf("Registration cancelled.\n");
        return;
    }
    if (strlen(buf) == 0) {
        printf("Registration failed: password is required.\n");
        return;
    }
    if (!validate_password(buf)) {
        printf("Registration failed: password must be 6-30 printable characters, no spaces or |.\n");
        return;
    }
    strncpy(c.password, buf, sizeof(c.password) - 1);
    c.password[sizeof(c.password) - 1] = '\0';

    c.is_active = 1;   /* New accounts are active by default */

    /* ---- Save to file ---- */
    if (save_customer(&c)) {
        printf("\nRegistration successful! Customer ID: %s\n", c.id);
        printf("You can now log in with this ID and password.\n");
    } else {
        printf("Registration failed: could not write to customer file.\n");
    }
}

/*
 * customer_login - Authenticates an existing customer.
 *
 * Logic:
 *   1. Prompt for customer ID and password.
 *   2. Load all customers from the file into a local array.
 *   3. Search the array for a matching ID with the same password and is_active == 1.
 *   4. If found, print a welcome message. Otherwise, print an error.
 *
 * The Customer array is allocated on the stack (bounded by MAX_CUSTOMERS).
 */
int customer_login(char *customer_id_out, int id_size) {
    Customer customers[MAX_CUSTOMERS];
    int count = 0;
    char id_buf[LINE_SIZE];
    char pwd_buf[LINE_SIZE];

    printf("\n----- Customer Login -----\n");

    printf("Enter customer ID: ");
    if (read_line(id_buf, sizeof(id_buf)) == 0) {
        printf("Login cancelled.\n");
        return -1;
    }
    if (strlen(id_buf) == 0) {
        printf("Login failed: customer ID is required.\n");
        return 0;
    }
    if (strlen(id_buf) >= ID_SIZE) {
        printf("Login failed: customer ID too long.\n");
        return 0;
    }
    to_uppercase(id_buf);

    printf("Enter password: ");
    if (read_line(pwd_buf, sizeof(pwd_buf)) == 0) {
        printf("Login cancelled.\n");
        return -1;
    }
    if (strlen(pwd_buf) == 0) {
        printf("Login failed: password is required.\n");
        return 0;
    }
    if (strlen(pwd_buf) >= PASS_SIZE) {
        printf("Login failed: password too long.\n");
        return 0;
    }

    /* Load all records from the persistent file */
    if (!load_customers(customers, &count)) {
        printf("Customer file is damaged. Please contact the administrator.\n");
        return -1;
    }

    if (count == 0) {
        printf("No customer records found. Please register first.\n");
        return 0;
    }

    /* Find customer by ID */
    int index = find_customer(customers, count, id_buf);

    if (index == -1) {
        printf("Invalid ID or password.\n");
        return 0;
    }

    if (strcmp(customers[index].password, pwd_buf) != 0) {
        printf("Invalid ID or password.\n");
        return 0;
    }

    if (customers[index].is_active == 0) {
        printf("Login failed: account is inactive.\n");
        return 0;
    }

    printf("\nLogin successful! Welcome, %s (ID: %s)\n",
           customers[index].name, customers[index].id);

    /* Copy customer ID to output buffer */
    strncpy(customer_id_out, id_buf, id_size - 1);
    customer_id_out[id_size - 1] = '\0';

    return 1;
}

/*
 * save_customer - Appends a single customer record to the data file.
 *
 * Parameters:
 *   c - pointer to the Customer struct to save
 *
 * Returns:
 *   1 on success, 0 on failure (file error).
 *
 * File format (one customer per line, pipe-delimited):
 *   id|name|phone|password|is_active
 *
 * We open in append mode ("a") so existing records are never overwritten,
 * satisfying the "preserve records after the application closes" rule.
 * Every field is written with fprintf; we check the return value and
 * verify fclose succeeded.
 */
static int save_customer(const Customer *c) {
    FILE *file;
    int result;

    file = fopen(CUSTOMER_FILE, "a");
    if (file == NULL) {
        perror("Error opening customer file for writing");
        return 0;
    }

    result = fprintf(file, "%s|%s|%s|%s|%d\n",
                     c->id, c->name, c->phone, c->password, c->is_active);

    if (result < 0) {
        perror("Error writing to customer file");
        fclose(file);
        return 0;
    }

    if (fclose(file) != 0) {
        perror("Error closing customer file");
        return 0;
    }

    return 1;
}

/*
 * save_customers_all - Writes all customer records crash-safely.
 *
 * Logic:
 *   1. Remove any stale customers.bak (customers.txt still intact here).
 *   2. Open data/customers.tmp for writing.
 *   3. Write every customer record, checking each fprintf result.
 *   4. Close the temp file, checking fclose result.
 *   5. Rename the temp file over data/customers.txt.
 *      If rename fails (target exists), rename customers.txt to customers.bak
 *      as a safety copy, then rename tmp to customers.txt.
 *      If that second rename also fails, rename customers.bak back to
 *      customers.txt, delete tmp, and return 0.
 *   6. On success, delete customers.bak.
 *
 * The original customers.txt is never remove()'d directly.
 *
 * Parameters:
 *   list   - array of Customer structs to write
 *   count  - number of valid entries
 *
 * Returns:
 *   1 on success, 0 on failure.
 */
int save_customers_all(const Customer *list, int count) {
    FILE *tmp = NULL;

    /* Step 0: Remove any stale customers.bak (customers.txt still intact here). */
    if (remove("data/customers.bak") != 0) {
        if (errno != ENOENT) {
            perror("Error removing stale customers.bak");
            return 0;
        }
    }

    /* Step 1: Write to temp file first */
    tmp = fopen("data/customers.tmp", "w");
    if (tmp == NULL) {
        perror("Error opening temp customer file");
        return 0;
    }

    /* Step 2: Write all records, checking each fprintf */
    for (int i = 0; i < count; i++) {
        int result = fprintf(tmp, "%s|%s|%s|%s|%d\n",
                             list[i].id, list[i].name, list[i].phone,
                             list[i].password, list[i].is_active);
        if (result < 0) {
            perror("Error writing to temp customer file");
            fclose(tmp);
            remove("data/customers.tmp");
            return 0;
        }
    }

    /* Step 3: Close temp file, checking result */
    if (fclose(tmp) != 0) {
        perror("Error closing temp customer file");
        remove("data/customers.tmp");
        return 0;
    }
    tmp = NULL;

    /* Step 4: Rename temp over original */
    if (rename("data/customers.tmp", CUSTOMER_FILE) != 0) {
        /* Windows: rename fails if target exists; move original to .bak first */
        if (rename(CUSTOMER_FILE, "data/customers.bak") != 0) {
            perror("Error moving customers.txt to customers.bak");
            remove("data/customers.tmp");
            return 0;
        }

        if (rename("data/customers.tmp", CUSTOMER_FILE) != 0) {
            perror("Error renaming temp customer file to customers.txt");

            /* Restore original from .bak */
            if (rename("data/customers.bak", CUSTOMER_FILE) != 0) {
                perror("Error restoring customers.txt from customers.bak");
            }
            remove("data/customers.tmp");
            return 0;
        }

        /* Second rename succeeded; delete the .bak safety copy */
        remove("data/customers.bak");
    }

    return 1;
}

/*
 * load_customers - Reads all customer records from the data file into an array.
 *
 * Parameters:
 *   customers - output array (caller must allocate MAX_CUSTOMERS entries)
 *   count     - output pointer; set to the number of records read
 *
 * Returns:
 *   1 on success.
 *   0 if a corrupted line is found or there are more than MAX_CUSTOMERS
 *     records in the file (a warning is printed to stderr in those cases).
 *
 * If the file does not exist yet (first run), count is set to 0 and we
 * return 1 (success, no records). This is not an error.
 *
 * Recovery: if customers.txt is missing but customers.bak exists, rename
 * it back and print "Recovered customers.txt from backup."
 *
 * Parsing: each line is read with fgets, then split on '|' characters
 * using sscanf scanset. The is_active field is parsed with %d.
 */
int load_customers(Customer customers[], int *count) {
    FILE *file;
    char line[LINE_SIZE];
    int n = 0;
    int corrupted = 0;
    int line_no = 0;

    *count = 0;

    /* Recovery: if customers.txt is missing but customers.bak exists, restore it */
    file = fopen(CUSTOMER_FILE, "r");
    if (file == NULL) {
        if (errno == ENOENT) {
            FILE *bak = fopen("data/customers.bak", "r");
            if (bak != NULL) {
                fclose(bak);
                if (rename("data/customers.bak", CUSTOMER_FILE) == 0) {
                    printf("Recovered customers.txt from backup.\n");
                    file = fopen(CUSTOMER_FILE, "r");
                    if (file == NULL) {
                        perror(CUSTOMER_FILE);
                        return 0;
                    }
                } else {
                    perror("Error restoring customers.txt from backup");
                    return 0;
                }
            } else {
                /* File does not exist yet (first run) - not an error */
                return 1;
            }
        } else {
            perror(CUSTOMER_FILE);
            return 0;
        }
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        line_no++;
        /* Skip empty lines */
        if (line[0] == '\n' || line[0] == '\0') {
            continue;
        }

        /* Stop if we reach the array capacity */
        if (n >= MAX_CUSTOMERS) {
            fprintf(stderr, "Warning: more than %d customer records in file. Extra records ignored.\n", MAX_CUSTOMERS);
            corrupted = 1;
            continue;
        }

        /* Parse pipe-delimited fields using sscanf scanset.
           Widths are SIZE-1 so the null terminator fits in the field array. */
        int fields = sscanf(line, "%19[^|]|%49[^|]|%16[^|]|%30[^|]|%d",
                            customers[n].id, customers[n].name, customers[n].phone,
                            customers[n].password, &customers[n].is_active);

        if (fields < 5) {
            fprintf(stderr, "Warning: corrupted record at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        if (customers[n].is_active != 0 && customers[n].is_active != 1) {
            fprintf(stderr, "Warning: bad is_active field at line %d skipped.\n", line_no);
            corrupted = 1;
            continue;
        }

        n++;
    }

    if (fclose(file) != 0) {
        perror("Error closing customer file");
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
 * find_customer - Finds the index of a customer by ID (case-sensitive, IDs stored uppercase).
 *
 * Parameters:
 *   customers - array of Customer structs
 *   count     - number of valid entries
 *   id        - the customer ID to look for
 *
 * Returns:
 *   Index of the customer in the array, or -1 if not found.
 */
int find_customer(const Customer *list, int count, const char *id) {
    for (int i = 0; i < count; i++) {
        if (strcmp(list[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

/*
 * validate_customer_id - Checks that a customer ID is non-empty and contains
 * only alphanumeric characters, underscores, or hyphens.
 */
static int validate_customer_id(const char *id) {
    int i;
    int len;
    if (id == NULL) {
        return 0;
    }
    len = (int)strlen(id);
    if (len < 3 || len >= ID_SIZE) {
        return 0;
    }
    for (i = 0; i < len; i++) {
        if (!isalnum((unsigned char)id[i])) {
            return 0;
        }
    }
    return 1;
}

/*
 * validate_name - Checks that a name is non-empty, within length, and contains
 * only letters, spaces, hyphens, or apostrophes.
 */
int validate_name(const char *name) {
    int i;
    int len;
    if (name == NULL) {
        return 0;
    }
    len = (int)strlen(name);
    if (len < 2 || len >= NAME_SIZE) {
        return 0;
    }
    for (i = 0; i < len; i++) {
        if (!isalpha((unsigned char)name[i]) && name[i] != ' ') {
            return 0;
        }
    }
    return 1;
}

/*
 * validate_phone - Checks that a phone number contains only digits, spaces,
 * plus signs, or hyphens, and is within length.
 */
int validate_phone(const char *phone) {
    int i;
    int len;
    int has_plus;
    if (phone == NULL) {
        return 0;
    }
    len = (int)strlen(phone);
    if (len < 7 || len >= PHONE_SIZE) {
        return 0;
    }
    has_plus = 0;
    for (i = 0; i < len; i++) {
        if (phone[i] == '+') {
            if (i != 0 || has_plus) {
                return 0;
            }
            has_plus = 1;
        } else if (!isdigit((unsigned char)phone[i])) {
            return 0;
        }
    }
    return 1;
}

/*
 * validate_password - Checks that a password is between 6 and PASS_SIZE-1
 * characters and is not empty.
 */
int validate_password(const char *pwd) {
    int i;
    int len;
    if (pwd == NULL) {
        return 0;
    }
    len = (int)strlen(pwd);
    if (len < 6 || len >= PASS_SIZE) {
        return 0;
    }
    for (i = 0; i < len; i++) {
        if (pwd[i] == ' ' || pwd[i] == '|' || pwd[i] < 32 || pwd[i] > 126) {
            return 0;
        }
    }
    return 1;
}

/*
 * to_uppercase - Converts a string to uppercase in place.
 * Used so that case variants of the same ID cannot create duplicates.
 */
void to_uppercase(char *s) {
    if (s == NULL) {
        return;
    }
    for (int i = 0; s[i] != '\0'; i++) {
        s[i] = (char)toupper((unsigned char)s[i]);
    }
}
