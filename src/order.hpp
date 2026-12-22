#pragma once

#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "menu.hpp"

struct Choice {
    std::string course;
    std::optional<Dish> dish;  // empty when the customer skipped the course
};

// One dish the customer built: its allergies and a choice for every course.
struct Bowl {
    std::set<Allergen> allergies;
    std::vector<Choice> choices;

    int price() const;
    std::vector<std::string> items() const;  // names of the chosen dishes
};

struct Order {
    int number = 0;
    std::string time;
    std::vector<Bowl> bowls;

    int total() const;
};

std::string join(const std::vector<std::string>& parts, const std::string& separator);
std::string allergyNames(const std::set<Allergen>& allergies);  // "Wheat; Peanuts"

// "Rice noodles ................ 75 Kč"
std::string priceLine(const std::string& name, int price, std::size_t width = 30);

std::string receipt(const Order& order);

// One saved line of orders.csv: one dish of one order.
struct OrderRecord {
    int order;
    std::string time;  // "YYYY-MM-DD HH:MM:SS"
    std::vector<std::string> allergies;
    std::vector<std::string> items;
    int price;
};

// The orders file: Order, Time, Dish, Allergies, Items, Price (Kč), one row per dish.
// It does not depend on the menu, so changing menu.csv never breaks old orders.
class OrdersFile {
public:
    explicit OrdersFile(std::filesystem::path file);  // reads it; throws FileError

    const std::vector<OrderRecord>& records() const { return records_; }
    int nextOrderNumber() const;
    bool append(const Order& order);  // false if the file cannot be written

private:
    std::filesystem::path file_;
    char delimiter_ = ',';
    std::vector<OrderRecord> records_;
};
