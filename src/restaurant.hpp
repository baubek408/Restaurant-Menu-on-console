#pragma once

#include <filesystem>
#include <functional>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

#include "console.hpp"
#include "menu.hpp"
#include "order.hpp"
#include "pin.hpp"

struct Settings {
    std::filesystem::path menuFile = "menu.csv";
    std::filesystem::path ordersFile = "orders.csv";
    std::filesystem::path pinFile = "staff_pin.txt";
    std::uint32_t pinIterations = kPinIterations;  // tests use fewer, to run fast
    std::function<double()> clock = steadySeconds;
};

class Restaurant {
public:
    Restaurant(Console& console, std::vector<Course> menu, OrdersFile& orders,
               const Settings& settings);

    void run();                   // until the customer chooses to leave
    std::optional<Bowl> buildBowl();  // empty if the customer went back out of it

private:
    void takeOrder();
    bool checkout(Order& order);
    void removeDish(Order& order);
    void showCart(const Order& order);
    void staffMode();

    Console& console_;
    std::vector<Course> menu_;
    OrdersFile& orders_;
    const Settings& settings_;
    Lockout lockout_;
};

// Ask for a new staff PIN twice and save its hash. True if it was saved.
bool setPin(Console& console, const Settings& settings);

// The whole program. Returns the exit code.
int runRestaurant(std::istream& in, std::ostream& out, const Settings& settings, bool color,
                  bool hideSecrets);
int runSetPin(std::istream& in, std::ostream& out, const Settings& settings, bool hideSecrets);
