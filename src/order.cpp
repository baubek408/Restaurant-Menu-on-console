#include "order.hpp"

#include <fstream>
#include <system_error>

int Order::total() const {
    int sum = 0;
    for (const Choice& choice : choices) {
        if (choice.dish) {
            sum += choice.dish->price;
        }
    }
    return sum;
}

std::string csvField(const std::string& value) {
    if (value.find_first_of(",\"\r\n") == std::string::npos) {
        return value;
    }
    std::string quoted = "\"";
    for (char c : value) {
        quoted += c;
        if (c == '"') {
            quoted += '"';
        }
    }
    return quoted + "\"";
}

std::string csvHeader(const std::vector<Course>& menu) {
    std::string header = "Time,Allergies";
    for (const Course& course : menu) {
        header += "," + csvField(course.title);
    }
    return header + ",Total (Kč)";
}

std::string csvRow(const Order& order, const std::string& time) {
    std::string allergies;
    for (Allergen allergen : order.allergies) {
        allergies += (allergies.empty() ? "" : "; ") + allergenName(allergen);
    }
    std::string row = csvField(time) + "," + csvField(allergies);
    for (const Choice& choice : order.choices) {
        row += "," + (choice.dish ? csvField(choice.dish->name) : "");
    }
    return row + "," + std::to_string(order.total());
}

bool saveOrder(const std::filesystem::path& file, const Order& order,
               const std::vector<Course>& menu, const std::string& time) {
    std::error_code error;
    const bool isNew = !std::filesystem::exists(file, error) ||
                       std::filesystem::file_size(file, error) == 0;
    std::ofstream out(file, std::ios::app);
    if (!out) {
        return false;
    }
    if (isNew) {
        out << csvHeader(menu) << '\n';
    }
    out << csvRow(order, time) << '\n';
    return static_cast<bool>(out);
}
