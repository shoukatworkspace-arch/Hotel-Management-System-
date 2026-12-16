#ifndef HOTEL_H
#define HOTEL_H

/*
 * hotel.h - Common header shared by all modules.
 * Contains constants, structures, and all function prototypes.
 */

/* String size limits (prevents buffer overflow) */
#define NAME_SIZE       50    /* Max length of a customer name          */
#define ID_SIZE         20    /* Max length of a customer / room ID     */
#define PHONE_SIZE      17    /* Max length of a phone number           */
#define PASS_SIZE       31    /* Max length of a password               */
#define TYPE_SIZE       16    /* Max length of a room type string       */
#define LINE_SIZE       256   /* Max length of a file line buffer       */

/* Capacity limits */
#define MAX_ROOMS       100   /* Maximum number of hotel rooms          */
#define MAX_CUSTOMERS   100   /* Maximum number of customer records     */
#define MAX_BOOKINGS    1000  /* Maximum number of bookings             */

/* Admin login attempts */
#define MAX_ATTEMPTS    3     /* Maximum failed login attempts allowed  */

/* Main menu exit option */
#define MENU_EXIT       4     /* Option number used to quit the program */

/* Room status codes */
#define ROOM_AVAILABLE  0     /* Room is available for booking          */
#define ROOM_OCCUPIED   1     /* Room is currently occupied             */
#define ROOM_MAINTENANCE 2    /* Room is under maintenance              */

/* Room menu options */
#define ROOM_MENU_ADD       1
#define ROOM_MENU_VIEW      2
#define ROOM_MENU_EDIT      3
#define ROOM_MENU_DELETE    4
#define ROOM_MENU_BACK      5

/* Customer menu options */
#define CUSTOMER_MENU_REGISTER 1
#define CUSTOMER_MENU_LOGIN    2
#define CUSTOMER_MENU_BACK     3

/* Data file paths */
#define ROOM_FILE       "data/rooms.txt"
#define ROOM_TMP_FILE   "data/rooms.tmp"
#define CUSTOMER_FILE   "data/customers.txt"
#define ADMIN_FILE      "data/admin.txt"

/* Customer structure (Module 3) */
typedef struct {
    char id[ID_SIZE];                /* Unique customer identifier           */
    char name[NAME_SIZE];            /* Full name                            */
    char phone[PHONE_SIZE];          /* Contact phone number                 */
    char password[PASS_SIZE];        /* Account password                     */
    int is_active;                   /* 1 = active account, 0 = inactive     */
} Customer;

/* Room structure (Module 4) */
typedef struct {
    int room_number;                 /* Unique room number                   */
    char type[TYPE_SIZE];            /* Room type: Single, Double, Suite     */
    int price_cents;                 /* Price per night in cents (integer)   */
    int status;                      /* ROOM_AVAILABLE, ROOM_OCCUPIED, ROOM_MAINTENANCE */
} Room;

/* Safe input prototypes (defined in src/input.c) */
int read_line(char *buf, size_t size);
int read_int(const char *prompt, int min, int max, int *out);

/* Module prototypes */
int admin_login(void);
void admin_dashboard(void);
int load_rooms(Room rooms[], int *count);
int find_room(Room rooms[], int count, int room_number);
int save_rooms_all(Room rooms[], int count);
int room_is_available(const Room *r);
const char *room_status_text(int status);
int validate_room_type(const char *type);
void normalize_room_type(char *type);
int parse_date(const char *s, int *y, int *m, int *d);
int days_between(int y1, int m1, int d1, int y2, int m2, int d2);
void today_date(char *out, size_t size);
/* Booking status codes */
#define BOOKING_ACTIVE      1     /* Booking is active                      */
#define BOOKING_CANCELLED   2     /* Booking was cancelled                  */
#define BOOKING_CHECKED_IN  3     /* Customer has checked in                */
#define BOOKING_COMPLETED   4     /* Booking is completed                   */

/* Booking menu options */
#define BOOKING_MENU_BOOK       1
#define BOOKING_MENU_MY_BOOKINGS 2
#define BOOKING_MENU_CANCEL     3
#define BOOKING_MENU_LOGOUT     4

/* Maximum stay in nights */
#define MAX_STAY_NIGHTS   30

/* Booking data file paths */
#define BOOKING_FILE      "data/bookings.txt"
#define BOOKING_TMP_FILE  "data/bookings.tmp"

/* Booking structure (Module 7) */
typedef struct {
    int booking_id;              /* Unique booking identifier             */
    char customer_id[ID_SIZE];   /* Customer who made the booking         */
    int room_number;             /* Room that was booked                  */
    char check_in[11];           /* Check-in date (YYYY-MM-DD)            */
    char check_out[11];          /* Check-out date (YYYY-MM-DD)           */
    int status;                  /* BOOKING_ACTIVE, CANCELLED, CHECKED_IN, COMPLETED */
    int total_cents;             /* Total price in cents                  */
} Booking;

/* Booking module prototypes */
int load_bookings(Booking *list, int max, int *count);
int save_bookings_all(const Booking *list, int count);
int find_booking(const Booking *list, int count, int booking_id);
int dates_overlap(const char *in1, const char *out1, const char *in2, const char *out2);
int room_free_for_dates(const Booking *list, int count, const Room *rooms, int room_count, int room_number, const char *in, const char *out);
int customer_has_any_booking(const Booking *list, int count, const char *customer_id);
int room_has_any_booking(const Booking *list, int count, int room_number);
int customer_has_open_booking(const Booking *list, int count, const char *customer_id);
int customer_has_open_booking(const Booking *list, int count, const char *customer_id);
const char *booking_status_text(int status);
void customer_portal_module(void);
void customer_register(void);

void room_module(void);
void checkinout_module(void);
void availability_module(void);
int find_customer(const Customer *list, int count, const char *id);
int ask_customer_id(char *id, size_t size, const char *prompt);
void customer_records_module(void);
int save_customers_all(const Customer *list, int count);
int load_customers(Customer customers[], int *count);
void to_uppercase(char *s);
int customer_login(char *customer_id_out, int id_size);
int validate_name(const char *name);
int validate_phone(const char *phone);
int validate_password(const char *pwd);
void customer_search_module(void);

/* Tax (percent, integer). tax = (subtotal * TAX_PERCENT + 50) / 100 with long, half-up. */
#define TAX_PERCENT   10

/* Payment methods */
#define PAY_CASH      1
#define PAY_CARD      2
#define PAY_ONLINE    3

/* Capacity limits */
#define MAX_BILLS     1000
#define MAX_PAYMENTS  5000

/* Billing data file paths */
#define BILLS_FILE      "data/bills.txt"
#define BILLS_TMP_FILE  "data/bills.tmp"
#define PAYMENTS_FILE   "data/payments.txt"
#define PAYMENTS_TMP_FILE "data/payments.tmp"

/* Bill structure (Module 9) */
typedef struct {
    int booking_id;          /* Key: one bill per booking              */
    char customer_id[ID_SIZE]; /* Customer who owns the booking       */
    int room_number;         /* Room that was booked                   */
    int nights;              /* Booked nights                          */
    int rate_cents;          /* Nightly rate in cents                  */
    int extra_nights;        /* Late check-out extra nights            */
    int subtotal_cents;      /* Pre-tax subtotal in cents              */
    int tax_cents;           /* Tax in cents                           */
    int total_cents;         /* Total in cents                         */
    char departure[11];      /* Actual departure date (YYYY-MM-DD)     */
} Bill;

/* Payment structure (Module 9) */
typedef struct {
    int payment_id;          /* Unique payment identifier              */
    int booking_id;          /* Booking this payment belongs to        */
    int amount_cents;        /* Amount paid in cents                   */
    int method;              /* PAY_CASH, PAY_CARD, PAY_ONLINE         */
    char date[11];           /* Payment date (YYYY-MM-DD)              */
} Payment;

/* Billing module prototypes */
int load_bills(Bill *list, int max, int *count);
int save_bills_all(const Bill *list, int count);
int find_bill(const Bill *list, int count, int booking_id);
int load_payments(Payment *list, int max, int *count);
int save_payments_all(const Payment *list, int count);
int amount_paid(const Payment *list, int count, int booking_id);
const char *payment_method_text(int method);
int parse_money(const char *s, int *cents);
void format_money(char *out, size_t size, long cents);
int find_customer_name(const char *customer_id, char *name_out, size_t size);
void billing_module(void);
void reports_module(void);

#endif /* HOTEL_H */
