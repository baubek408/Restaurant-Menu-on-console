#include "restaurant.hpp"

#include <ostream>

#include "csv.hpp"
#include "report.hpp"

Restaurant::Restaurant(Console& console, std::vector<Course> menu, OrdersFile& orders,
                       const Settings& settings)
    : console_(console),
      menu_(std::move(menu)),
      orders_(orders),
      settings_(settings),
      lockout_(settings.clock) {}

void Restaurant::run() {
    std::ostream& out = console_.out;
    out << "######################################################\n"
        << "Hello! Welcome to our restaurant \"The Dragon's Soul\".\n"
        << "######################################################\n";
    while (true) {
        out << "\nWhat would you like to do?\n"
            << "1) Order food\n"
            << "2) Leave\n"
            << "3) Staff mode\n";
        switch (console_.askNumber(1, 3)) {
            case 1:
                takeOrder();
                break;
            case 2:
                return;
            default:
                staffMode();
        }
    }
}

// Step 0 asks the allergies, step k asks course k. "b" moves one step back.
std::optional<Bowl> Restaurant::buildBowl() {
    Bowl bowl;
    std::size_t step = 0;
    bool goingBack = false;
    const auto stepBack = [&] {
        goingBack = true;
        if (step == 1) {
            bowl.choices.clear();
        } else {
            bowl.choices.pop_back();
        }
        --step;
    };

    while (true) {
        if (step == 0) {
            const std::optional<std::set<Allergen>> allergies = console_.askAllergies();
            if (!allergies) {
                return std::nullopt;
            }
            bowl.allergies = *allergies;
            bowl.choices.clear();
            goingBack = false;
            step = 1;
            continue;
        }
        if (step > menu_.size()) {
            return bowl;
        }

        const Course& course = menu_[step - 1];
        const std::vector<Dish> dishes = course.safeDishes(bowl.allergies);
        if (dishes.empty()) {
            if (course.required) {
                console_.out << "\nSorry, every " << lower(course.title)
                             << " we have contains something you are allergic to.\n";
                step = 0;  // let the customer check the allergies, or go back
                continue;
            }
            if (goingBack) {
                stepBack();  // nothing to choose here, keep going back
            } else {
                bowl.choices.push_back({course.title, std::nullopt});
                ++step;
            }
            continue;
        }

        console_.out << '\n' << course.question() << '\n';
        for (std::size_t i = 0; i < dishes.size(); ++i) {
            console_.out << i + 1 << ") " << priceLine(dishes[i].name, dishes[i].price) << '\n';
        }
        if (!course.required) {
            console_.out << "0) No, thanks\n";
        }
        console_.out << "b) Back\n";
        const std::size_t hidden = course.dishes.size() - dishes.size();
        if (hidden > 0) {
            console_.out << "(" << hidden << (hidden == 1 ? " dish is" : " dishes are")
                         << " hidden because of your allergies)\n";
        }

        const std::optional<int> number =
            console_.askNumberOrBack(course.required ? 1 : 0, static_cast<int>(dishes.size()));
        if (!number) {
            stepBack();
            continue;
        }
        goingBack = false;
        bowl.choices.push_back(
            {course.title, *number == 0 ? std::nullopt : std::optional<Dish>(dishes[*number - 1])});
        ++step;
    }
}

void Restaurant::showCart(const Order& order) {
    console_.out << "\nYour order:\n";
    for (std::size_t i = 0; i < order.bowls.size(); ++i) {
        const Bowl& bowl = order.bowls[i];
        console_.out << "  " << i + 1 << ") "
                     << priceLine(join(bowl.items(), ", "), bowl.price(), 40) << '\n';
    }
    console_.out << "  Total: " << order.total() << " Kč\n";
}

void Restaurant::removeDish(Order& order) {
    console_.out << "\nWhich dish should be removed?\n";
    for (std::size_t i = 0; i < order.bowls.size(); ++i) {
        console_.out << i + 1 << ") " << join(order.bowls[i].items(), ", ") << '\n';
    }
    console_.out << "0) Keep everything\n";
    const int number = console_.askNumber(0, static_cast<int>(order.bowls.size()));
    if (number > 0) {
        order.bowls.erase(order.bowls.begin() + (number - 1));
        console_.out << "Dish " << number << " removed.\n";
    }
}

bool Restaurant::checkout(Order& order) {
    order.number = orders_.nextOrderNumber();
    order.time = now();
    if (!orders_.append(order)) {
        console_.error("Sorry, the order could not be saved to " +
                       settings_.ordersFile.string() + ". Please ask the staff for help.");
        return false;
    }
    console_.out << '\n' << receipt(order) << "Thank you! Order #" << order.number
                 << " is on its way.\n";
    return true;
}

void Restaurant::takeOrder() {
    Order order;
    const auto addDish = [&] {
        if (std::optional<Bowl> bowl = buildBowl()) {
            order.bowls.push_back(*bowl);
            console_.out << "\nDish " << order.bowls.size() << " added: "
                         << join(bowl->items(), ", ") << " (" << bowl->price() << " Kč).\n";
        }
    };

    addDish();
    while (true) {
        if (order.bowls.empty()) {
            console_.out << "\nYour order is empty.\n1) Add a dish\n2) Back to the start\n";
            if (console_.askNumber(1, 2) == 2) {
                return;
            }
            addDish();
            continue;
        }
        showCart(order);
        console_.out << "\n1) Add another dish\n"
                     << "2) Remove a dish\n"
                     << "3) Check out\n"
                     << "4) Cancel the whole order\n";
        switch (console_.askNumber(1, 4)) {
            case 1:
                addDish();
                break;
            case 2:
                removeDish(order);
                break;
            case 3:
                if (checkout(order)) {
                    return;
                }
                break;
            default:
                console_.out << "Order cancelled.\n";
                return;
        }
    }
}

void Restaurant::staffMode() {
    const std::optional<std::string> stored = loadPinHash(settings_.pinFile);
    if (!stored) {
        console_.error("Staff mode is not set up yet. The owner can set a PIN with: "
                       "./restaurant --set-pin");
        return;
    }
    if (const int wait = lockout_.secondsLeft()) {
        console_.error("Too many wrong PINs. Try again in " + std::to_string(wait) + " s.");
        return;
    }
    const bool correct = checkPin(console_.readSecret("Staff PIN: "), *stored);
    lockout_.record(correct);
    if (!correct) {
        const int wait = lockout_.secondsLeft();
        console_.error(wait ? "Wrong PIN. Staff mode is locked for " + std::to_string(wait) + " s."
                            : "Wrong PIN.");
        return;
    }

    while (true) {
        console_.out << "\nStaff mode\n"
                     << "1) Today's report\n"
                     << "2) All-time report\n"
                     << "3) Change the PIN\n"
                     << "0) Back to the customer screen\n";
        switch (console_.askNumber(0, 3)) {
            case 1:
                console_.out << formatReport(makeReport(orders_.records(), today()),
                                             "Report for " + today());
                break;
            case 2:
                console_.out << formatReport(makeReport(orders_.records(), ""),
                                             "All-time report");
                break;
            case 3:
                setPin(console_, settings_);
                break;
            default:
                return;
        }
    }
}

bool setPin(Console& console, const Settings& settings) {
    for (int attempt = 0; attempt < 3; ++attempt) {
        const std::string pin = console.readSecret("New staff PIN (4-8 digits, hidden): ");
        if (!isValidPin(pin)) {
            console.error("The PIN must be 4 to 8 digits.");
        } else if (console.readSecret("Repeat the PIN: ") != pin) {
            console.error("The PINs do not match.");
        } else if (!savePinHash(settings.pinFile, hashPin(pin, settings.pinIterations))) {
            console.error("Could not write " + settings.pinFile.string() + ".");
            return false;
        } else {
            console.out << "PIN saved.\n";
            return true;
        }
    }
    console.out << "PIN not changed.\n";
    return false;
}

int runRestaurant(std::istream& in, std::ostream& out, const Settings& settings, bool color,
                  bool hideSecrets) {
    Console console(in, out, color, hideSecrets);
    try {
        std::vector<Course> menu = loadMenu(settings.menuFile);
        OrdersFile orders(settings.ordersFile);
        Restaurant restaurant(console, std::move(menu), orders, settings);
        try {
            restaurant.run();
        } catch (const EndOfInput&) {
        }
    } catch (const FileError& error) {
        console.error(error.what());
        return 1;
    }
    out << "Thank you! Good bye and have a nice day! Come back again!\n";
    return 0;
}

int runSetPin(std::istream& in, std::ostream& out, const Settings& settings, bool hideSecrets) {
    Console console(in, out, false, hideSecrets);
    try {
        if (loadPinHash(settings.pinFile)) {
            out << "This replaces the current staff PIN.\n";
        }
        return setPin(console, settings) ? 0 : 1;
    } catch (const EndOfInput&) {
        return 1;
    } catch (const FileError& error) {
        console.error(error.what());
        return 1;
    }
}
