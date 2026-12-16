Hotel Management System (C)

Project description
-------------------
A command-line Hotel Management System written in C (C11). It manages rooms,
customers, bookings, billing, payments, reports and statistics through a text
menu. Data is stored as pipe-delimited text files in the data\ folder.

Features per module (12 modules)
--------------------------------
Module 1  - Project scaffolding and main menu loop
Module 2  - Admin authentication (login with up to 3 attempts)
Module 3  - Customer registration and login (portal)
Module 4  - Room management (add/view/edit/delete, availability)
Module 5  - Check-in / check-out flow
Module 6  - Customer portal (register, login, view bookings)
Module 7  - Booking creation, cancellation, my bookings
Module 8  - Room availability search and filtering
Module 9  - Billing and payments (bills, payments, history)
Module 10 - Search and update customers (name, phone, id, password reset)
Module 11 - Reports and statistics (occupancy, revenue, outstanding, stats, rooms)
Module 12 - Final package (docs, tests, git, clean sample data)

Folder structure
----------------
.
├── README.md
├── docs/
│   └── ARCHITECTURE.md
├── include/
│   └── hotel.h
├── src/
│   ├── admin.c
│   ├── billing.c
│   ├── booking.c
│   ├── customer.c
│   ├── dates.c
│   ├── input.c
│   ├── main.c
│   ├── reports.c
│   ├── room.c
│   └── search.c
├── tests/
│   ├── README.md
│   ├── run_tests.bat
│   ├── run_one.bat
│   ├── base/          (clean baseline data)
│   ├── cases/         (one folder per test case)
│   └── results/       (test output, gitignored)
└── data/              (clean sample data at runtime, gitignored)

Requirements
------------
- GCC (MinGW on Windows, gcc on Linux)
- Make is not required; compile with gcc directly
- VS Code (optional, for editing and debugging)

Compile and run (Windows)
-------------------------
gcc -Wall -Wextra -Wformat=2 -std=c11 -o hotel.exe src\*.c -I include
hotel.exe

Compile and run (Linux)
-----------------------
gcc -Wall -Wextra -Wformat=2 -std=c11 -o hotel src/*.c -I include
./hotel

Default admin login
-------------------
Username: admin
Password: admin123
WARNING: Change the default password in data\admin.txt before any real use.
Passwords are stored as plain text with no hashing (see known limitations).

Data file formats (one record per line, pipe-delimited)
-------------------------------------------------------
admin.txt:        username|password
customers.txt:    id|name|phone|password|is_active
rooms.txt:        room_number|type|price_cents|status
bookings.txt:     booking_id|customer_id|room_number|check_in|check_out|status|total_cents
bills.txt:        booking_id|customer_id|room_number|nights|rate_cents|extra_nights|subtotal_cents|tax_cents|total_cents|departure
payments.txt:     payment_id|booking_id|amount_cents|method|date

How to run the tests
--------------------
tests\run_tests.bat
It resets data\ from tests\base\ for every case, runs hotel.exe with the case
input, and writes one line per case to tests\results\SUMMARY.txt.

HOTEL_TODAY is for testing only
-------------------------------
Set HOTEL_TODAY=YYYY-MM-DD to force a fixed date (used by run_tests.bat). Do
not rely on it in production.

Known limitations
-----------------
- Passwords are stored as plain text; no hashing.
- Bills and payments are saved to separate files; they cannot be saved
  atomically together (a crash between the two saves can leave them
  inconsistent).
- Windows rename behavior: the safe-save pattern writes to a .tmp file then
  renames it over the original; on Windows a rename over an existing file
  replaces it, but a concurrent reader may see a brief gap.

Sample session
--------------
1. gcc -Wall -Wextra -Wformat=2 -std=c11 -o hotel.exe src\*.c -I include
2. set HOTEL_TODAY=2024-12-13
3. hotel.exe
4. Choose 1 (Admin Panel), log in as admin / admin123
5. Choose 5 (Reports), view Occupancy today, Revenue by date range, etc.
6. Choose 4 (Exit) to quit.
