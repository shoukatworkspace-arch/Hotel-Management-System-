<div align="center">

# 🏨 Hotel Management System

**A command-line hotel management system written in C (C11).**
Rooms, customers, bookings, billing, payments, reports and statistics, all from a simple text menu.

![C11](https://img.shields.io/badge/C-C11-00599C?logo=c&logoColor=white)
![GCC](https://img.shields.io/badge/compiler-GCC-orange)
![Platform](https://img.shields.io/badge/platform-Windows%20%7C%20Linux-lightgrey)
![Storage](https://img.shields.io/badge/storage-text%20files-green)

</div>

## 📖 Overview

The Hotel Management System is a console application that runs a small hotel from a text menu. An administrator manages rooms, customers, check-in and check-out, billing and reports, while customers can register, log in through a portal, search for available rooms and make bookings.

All data is stored as **pipe-delimited text files** in the `data/` folder, so there is no database to install. The project is built from 12 modules and includes a batch-file test suite with one folder per test case.

## ✨ Features

| Area | What it does |
|---|---|
| **Admin authentication** | Login with up to 3 attempts |
| **Customer portal** | Register, log in and view your own bookings |
| **Room management** | Add, view, edit and delete rooms; check availability |
| **Check-in / check-out** | Guest arrival and departure flow |
| **Bookings** | Create and cancel bookings; "My bookings" for customers |
| **Availability search** | Search and filter rooms that are free |
| **Billing and payments** | Generate bills, record payments, view payment history |
| **Customer search and update** | Find by name, phone or ID; update details; reset a password |
| **Reports and statistics** | Occupancy, revenue, outstanding balances, statistics, rooms |

## 🧩 Modules

| # | Module |
|---|---|
| 1 | Project scaffolding and main menu loop |
| 2 | Admin authentication (login with up to 3 attempts) |
| 3 | Customer registration and login (portal) |
| 4 | Room management (add / view / edit / delete, availability) |
| 5 | Check-in / check-out flow |
| 6 | Customer portal (register, login, view bookings) |
| 7 | Booking creation, cancellation, my bookings |
| 8 | Room availability search and filtering |
| 9 | Billing and payments (bills, payments, history) |
| 10 | Search and update customers (name, phone, id, password reset) |
| 11 | Reports and statistics (occupancy, revenue, outstanding, stats, rooms) |
| 12 | Final package (docs, tests, git, clean sample data) |

## 📁 Folder structure

```
.
├── README.md
├── docs/
│   └── ARCHITECTURE.md
├── include/
│   └── hotel.h
├── src/
│   ├── admin.c        admin login and panel
│   ├── billing.c      bills and payments
│   ├── booking.c      create / cancel / list bookings
│   ├── customer.c     registration, login, search, update
│   ├── dates.c        date helpers
│   ├── input.c        safe console input
│   ├── main.c         main menu loop
│   ├── reports.c      occupancy, revenue, statistics
│   ├── room.c         room management
│   └── search.c       availability search and filters
├── tests/
│   ├── README.md
│   ├── run_tests.bat  runs every test case
│   ├── run_one.bat    runs a single test case
│   ├── base/          clean baseline data
│   ├── cases/         one folder per test case
│   └── results/       test output (git-ignored)
└── data/              sample data at runtime (git-ignored)
```

## 🛠 Requirements

- **GCC** (MinGW on Windows, `gcc` on Linux)
- Make is **not** required; compile with `gcc` directly
- VS Code (optional, for editing and debugging)

## 🚀 Compile and run

**Windows**
```bat
gcc -Wall -Wextra -Wformat=2 -std=c11 -o hotel.exe src\*.c -I include
hotel.exe
```

**Linux**
```bash
gcc -Wall -Wextra -Wformat=2 -std=c11 -o hotel src/*.c -I include
./hotel
```

## 🔑 Default admin login

| Username | Password |
|---|---|
| `admin` | `admin123` |

> ⚠️ **Change the default password in `data\admin.txt` before any real use.** Passwords are stored as plain text with no hashing (see [Known limitations](#-known-limitations)).

## 🗂 Data file formats

One record per line, fields separated by `|`. Money is stored in cents.

| File | Fields |
|---|---|
| `admin.txt` | `username\|password` |
| `customers.txt` | `id\|name\|phone\|password\|is_active` |
| `rooms.txt` | `room_number\|type\|price_cents\|status` |
| `bookings.txt` | `booking_id\|customer_id\|room_number\|check_in\|check_out\|status\|total_cents` |
| `bills.txt` | `booking_id\|customer_id\|room_number\|nights\|rate_cents\|extra_nights\|subtotal_cents\|tax_cents\|total_cents\|departure` |
| `payments.txt` | `payment_id\|booking_id\|amount_cents\|method\|date` |

## 🧪 Running the tests

```bat
tests\run_tests.bat
```

For every test case the script resets `data\` from `tests\base\`, runs `hotel.exe` with the case's input, and writes one line per case to `tests\results\SUMMARY.txt`. To run a single case use `tests\run_one.bat`. See `tests/README.md` for details.

### `HOTEL_TODAY` (testing only)

Set `HOTEL_TODAY=YYYY-MM-DD` to force a fixed date. `run_tests.bat` uses it so results are repeatable. Do not rely on it in production.

## 🎬 Sample session

1. Compile: `gcc -Wall -Wextra -Wformat=2 -std=c11 -o hotel.exe src\*.c -I include`
2. Set a fixed date: `set HOTEL_TODAY=2024-12-13`
3. Run: `hotel.exe`
4. Choose **1** (Admin Panel) and log in as `admin` / `admin123`
5. Choose **5** (Reports) and view *Occupancy today*, *Revenue by date range*, and so on
6. Choose **4** (Exit) to quit

## ⚠️ Known limitations

- **Plain-text passwords:** passwords are stored without hashing.
- **Bills and payments are saved to separate files:** they cannot be saved atomically together, so a crash between the two saves can leave them inconsistent.
- **Windows rename behaviour:** the safe-save pattern writes to a `.tmp` file, then renames it over the original. On Windows a rename over an existing file replaces it, but a concurrent reader may briefly see a gap.

## 📚 Documentation

- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md): how the source files fit together
- [`tests/README.md`](tests/README.md): how the test cases are organised
