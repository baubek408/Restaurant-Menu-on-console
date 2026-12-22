# Restaurant Menu on console

[![tests](https://github.com/baubek408/Restaurant-Menu-on-console/actions/workflows/tests.yml/badge.svg)](https://github.com/baubek408/Restaurant-Menu-on-console/actions/workflows/tests.yml)

A console ordering app for an Asian-style restaurant, "The Dragon's Soul". Customers build
dishes step by step and are never offered anything they are allergic to; staff see sales
reports behind a PIN.

The first version was written in C#; this is a rewrite in C++17.

```text
Would you like sauce?
1) Teriyaki ...................... 10 Kč
2) Pad Thai ...................... 10 Kč
3) Sweet chilli & soy sauce ...... 10 Kč
4) Thai .......................... 10 Kč
0) No, thanks
b) Back
(1 dish is hidden because of your allergies)
> 2

Dish 1 added: Rice noodles, Beef, Broccoli, Pad Thai (143 Kč).
```

## For customers

1. **Allergies.** Type every number that applies (e.g. `1 6`), or `0` for none.
2. **Build the dish.** Each step lists only the dishes that are safe for you. Optional steps
   (vegetables, sauce) can be skipped with `0`. Type `b` to go one step back.
3. **Your order.** Add more dishes (each with its own allergies, so a whole table can
   order together), remove one, or cancel everything.
4. **Check out.** You get a receipt with an order number:

```text
============================================
The Dragon's Soul                   Order #1
2026-12-22 21:28:55
--------------------------------------------
Dish 1
  Egg noodles                          75 Kč
  Tofu                                 35 Kč
  Mushrooms                            15 Kč
  Teriyaki                             10 Kč
                          Dish total: 135 Kč
--------------------------------------------
TOTAL                                 135 Kč
============================================
```

## For staff

Choose **3) Staff mode** on the start screen and type the PIN. Staff can see:

- **today's report** and an **all-time report**: number of orders and dishes, revenue,
  average order, the five most ordered items, and how often each allergy came up;
- **change the PIN**.

Three wrong PINs in a row lock staff mode for 60 seconds; customers can keep ordering.

The owner sets the first PIN in the terminal (it is not shown while typing):

```bash
./restaurant --set-pin
```

Only a salted PBKDF2-SHA256 hash of the PIN is kept, in `staff_pin.txt`, readable only by
your user. Forgot the PIN? Run `--set-pin` again.

## Build and run

Needs a C++17 compiler and `make` (Linux or macOS). No libraries.

```bash
make             # builds ./restaurant
./restaurant     # run it from the project folder, next to menu.csv
```

| Option | Default | What it is |
|---|---|---|
| `--menu FILE` | `menu.csv` | Dishes, prices and allergens |
| `--orders FILE` | `orders.csv` | Every order, added at checkout |
| `--pin-file FILE` | `staff_pin.txt` | The staff PIN hash |
| `--set-pin` | | Set or change the staff PIN, then exit |

## Changing the menu

Edit `menu.csv` in Excel, LibreOffice or a text editor; no rebuild is needed.

```text
Course,Required,Dish,Price,Allergens
Base,yes,Egg noodles,75,Wheat; Eggs
Vegetables,no,Corn,18,
Sauce,no,Peanut sauce,10,Peanuts
```

- **Course**: the step; steps are asked in the order they first appear in the file.
- **Required**: `yes` if every dish needs one, `no` if the customer may skip the step.
- **Price**: whole Kč.
- **Allergens**: any of Wheat, Eggs, Fish, Crustacean shellfish, Tree nuts, Peanuts,
  Soybeans, separated by `;`.

Files saved by Excel with `;` between columns work too. If something is wrong, the app
says which line to fix and does not start.

The allergen data is for this demo only and does not describe a real restaurant.

## Orders file

`orders.csv` has one line per dish, so it opens as a table in any spreadsheet:

```text
Order,Time,Dish,Allergies,Items,Price (Kč)
1,2026-12-22 21:28:55,1,,Egg noodles; Tofu; Mushrooms; Teriyaki,135
```

It does not depend on the menu, so changing `menu.csv` never breaks old orders.

## Code

| File | Responsibility |
|---|---|
| `src/csv.*` | Reading and writing CSV (quotes, `;` from Excel, BOM) |
| `src/menu.*` | Allergens, dishes, courses; loading `menu.csv` |
| `src/order.*` | Dishes in an order, the receipt, `orders.csv` |
| `src/pin.*` | SHA-256, PBKDF2, the PIN file and the lockout |
| `src/console.*` | Reading answers, hidden PIN input |
| `src/report.*` | Staff reports |
| `src/restaurant.*` | The customer and staff screens |
| `src/main.cpp` | Command-line options |

## Tests

```bash
make test
```

The tests check SHA-256 and PBKDF2 against published values, the menu and orders files,
and complete customer and staff sessions. They are built with AddressSanitizer and
UndefinedBehaviorSanitizer, so memory errors make them fail as well.
