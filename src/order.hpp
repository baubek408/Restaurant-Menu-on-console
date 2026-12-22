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

struct Order {
    std::set<Allergen> allergies;
    std::vector<Choice> choices;

    int total() const;
};

// Quote a value for CSV if it contains a comma, quote or line break.
std::string csvField(const std::string& value);
std::string csvHeader(const std::vector<Course>& menu);
std::string csvRow(const Order& order, const std::string& time);

// Append the order to a CSV file, writing the header first if the file is new.
bool saveOrder(const std::filesystem::path& file, const Order& order,
               const std::vector<Course>& menu, const std::string& time);
