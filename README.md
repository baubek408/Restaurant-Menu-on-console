# Restaurant Menu on console

[![tests](https://github.com/baubek408/Restaurant-Menu-on-console/actions/workflows/tests.yml/badge.svg)](https://github.com/baubek408/Restaurant-Menu-on-console/actions/workflows/tests.yml)

A console ordering app for an Asian-style restaurant, "The Dragon's Soul": the customer
builds a dish step by step and never gets offered anything they are allergic to.

The first version was written in C#; this is a rewrite in C++17.

```text
And the last one: a sauce?
1) Teriyaki ...................... 10 Kč
2) Pad Thai ...................... 10 Kč
3) Sweet chilli & soy sauce ...... 10 Kč
4) Thai .......................... 10 Kč
0) No, thanks
(1 dish is hidden because of your allergies)
> 2

Your order:
  Base:       Rice noodles .................. 75 Kč
  Meat:       Beef .......................... 45 Kč
  Vegetables: Broccoli ...................... 13 Kč
  Sauce:      Pad Thai ...................... 10 Kč
  Total: 143 Kč
```

## How an order works

1. **Allergies.** The customer types every number that applies (e.g. `1 6`), or `0` for none.
2. **Base, meat, vegetables, sauce.** Each step lists only the dishes that are safe for the
   customer, numbered from 1. Vegetables and sauce can be skipped with `0`.
3. **Confirm.** The app shows the order and total; once placed, it is added to `orders.csv`.

Typing something that is not a listed number shows a message and asks again.
Ctrl+D ends the program.

## Build and run

Needs a C++17 compiler and `make` (Linux or macOS).

```bash
make            # builds ./restaurant
./restaurant    # orders go to orders.csv in the current folder
./restaurant my_orders.csv
```

`orders.csv` keeps every order, one per line, and opens in any spreadsheet:

```text
Time,Allergies,Base,Meat,Vegetables,Sauce,Total (Kč)
2026-12-22 20:37:42,Peanuts,Rice noodles,Beef,Broccoli,Pad Thai,143
```

## Code

| File | Responsibility |
|---|---|
| `src/menu.*` | Allergens, dishes, prices and the four courses |
| `src/order.*` | The order, its total and the CSV file |
| `src/restaurant.*` | Reading answers and walking the customer through an order |
| `src/main.cpp` | Starts the program |
| `tests/tests.cpp` | Tests |

The menu lives in `restaurantMenu()` in `src/menu.cpp`: add a dish there and it appears in
the app, with its allergens taken into account.

The allergen data is for this demo only and does not describe a real restaurant.

## Tests

```bash
make test
```

Tests are built with AddressSanitizer and UndefinedBehaviorSanitizer, so memory errors make
them fail as well.
