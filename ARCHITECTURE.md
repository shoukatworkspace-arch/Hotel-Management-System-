ARCHITECTURE - Hotel Management System
======================================

Module list with source file names
----------------------------------
Module 1  - src/main.c          - Program entry point, main menu loop
Module 2  - src/admin.c         - Admin authentication and dashboard
Module 3  - src/customer.c      - Customer data loading and management
Module 4  - src/room.c          - Room management (add/view/edit/delete)
Module 5  - src/checkinout.c    - Check-in / check-out flow
Module 6  - src/records.c       - Customer record management (admin only)
Module 7  - src/booking.c       - Booking creation, cancellation, listing
Module 8  - src/availability.c  - Room availability search and filtering
Module 9  - src/billing.c       - Billing and payments
Module 10 - src/search.c        - Search and update customers
Module 11 - src/reports.c       - Reports and statistics
Module 12 - Final package       - Docs, tests, git, clean sample data

Supporting files
----------------
- include/hotel.h   - Shared constants, structs, and prototypes
- src/dates.c       - Date parsing and day-difference utilities
- src/input.c       - Safe input (read_line, read_int)

Module call graph
-----------------
main.c
  -> admin_dashboard()           (admin.c)
       -> admin_login()          (admin.c)
       -> room_module()          (room.c)
       -> customer_records_module()(records.c)
       -> checkinout_module()    (checkinout.c)
       -> billing_module()       (billing.c)
       -> reports_module()       (reports.c)
  -> customer_portal_module()    (customer.c / booking.c)
  -> availability_module()       (availability.c)

reports.c calls load_rooms, load_bookings, load_bills, load_payments,
load_customers, amount_paid, format_money, find_customer_name (all exposed
via include/hotel.h).

Safe-save pattern
-----------------
Data files are updated atomically where possible:
1. Write the new contents to a temporary file (data/<name>.tmp).
2. Rename the original to a backup (data/<name>.bak).
3. Rename the .tmp file over the original (data/<name>.txt).
4. On failure, restore from .bak if present.

Loaders return 0 on a corrupted line (warning printed with line number only;
no line content is printed, so passwords never leak). Callers refuse to
proceed when a load fails.

Notes
-----
- No global variables; helpers are static within their module.
- int cents only; no double or float anywhere.
- fgets/strtol for input; no scanf/atoi.
- Warnings print line numbers, never line content (password safety).
