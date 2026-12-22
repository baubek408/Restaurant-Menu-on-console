#pragma once

#include <filesystem>
#include <iosfwd>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "menu.hpp"
#include "order.hpp"

// Thrown when the input ends (Ctrl+D or end of a file), so the program can say goodbye.
struct EndOfInput {};

// A whole number, or nothing if the text is not exactly one (spaces around are fine).
std::optional<int> parseNumber(const std::string& text);

// "1 6" or "1, 6" -> {Wheat, Peanuts}; "0" -> no allergies; nothing if the input is invalid.
std::optional<std::set<Allergen>> parseAllergies(const std::string& text);

class Console {
public:
    Console(std::istream& in, std::ostream& out, bool color);

    std::string readLine();
    void error(const std::string& message);
    int askNumber(int min, int max);
    std::set<Allergen> askAllergies();

    std::ostream& out;

private:
    std::istream& in_;
    bool color_;
};

// Walk the customer through every course. Nothing if a required course has no safe dish.
std::optional<Order> takeOrder(Console& console, const std::vector<Course>& menu);

// The whole program: greet, take orders until the customer is done, save each one.
int run(std::istream& in, std::ostream& out, const std::filesystem::path& ordersFile,
        bool color);
