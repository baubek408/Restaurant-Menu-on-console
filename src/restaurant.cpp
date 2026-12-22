#include "restaurant.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <ctime>
#include <istream>
#include <ostream>
#include <sstream>

namespace {

constexpr int kNameWidth = 30;

std::string trim(const std::string& text) {
    const auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && isSpace(text[begin])) {
        ++begin;
    }
    while (end > begin && isSpace(text[end - 1])) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::string lower(std::string text) {
    for (char& c : text) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return text;
}

// "Rice noodles ................ 75 Kč"
std::string priceLine(const std::string& name, int price) {
    std::string dots(name.size() < kNameWidth ? kNameWidth - name.size() : 1, '.');
    return name + " " + dots + " " + std::to_string(price) + " Kč";
}

std::string currentTime() {
    std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    char buffer[32];
    std::strftime(buffer, sizeof buffer, "%Y-%m-%d %H:%M:%S", &local);
    return buffer;
}

void showOrder(std::ostream& out, const Order& order) {
    out << "\nYour order:\n";
    std::size_t width = 0;
    for (const Choice& choice : order.choices) {
        width = std::max(width, choice.course.size());
    }
    for (const Choice& choice : order.choices) {
        const std::string label = choice.course + ":" + std::string(width - choice.course.size(), ' ');
        out << "  " << label << " "
            << (choice.dish ? priceLine(choice.dish->name, choice.dish->price) : "-") << '\n';
    }
    out << "  Total: " << order.total() << " Kč\n";
}

}  // namespace

std::optional<int> parseNumber(const std::string& text) {
    const std::string number = trim(text);
    int value = 0;
    const char* first = number.data();
    const char* last = first + number.size();
    const auto [end, error] = std::from_chars(first, last, value);
    if (number.empty() || error != std::errc() || end != last) {
        return std::nullopt;
    }
    return value;
}

std::optional<std::set<Allergen>> parseAllergies(const std::string& text) {
    std::string spaced = text;
    for (char& c : spaced) {
        if (c == ',') {
            c = ' ';
        }
    }
    std::istringstream words(spaced);
    std::set<Allergen> allergies;
    bool none = false;
    std::string word;
    int count = 0;
    while (words >> word) {
        ++count;
        const std::optional<int> number = parseNumber(word);
        if (!number || *number < 0 || *number > static_cast<int>(allergenList().size())) {
            return std::nullopt;
        }
        if (*number == 0) {
            none = true;
        } else {
            allergies.insert(static_cast<Allergen>(*number));
        }
    }
    if (count == 0 || (none && !allergies.empty())) {
        return std::nullopt;
    }
    return allergies;
}

Console::Console(std::istream& in, std::ostream& out, bool color)
    : out(out), in_(in), color_(color) {}

std::string Console::readLine() {
    out << "> " << std::flush;
    std::string line;
    if (!std::getline(in_, line)) {
        out << '\n';
        throw EndOfInput{};
    }
    return line;
}

void Console::error(const std::string& message) {
    if (color_) {
        out << "\033[31m" << message << "\033[0m\n";
    } else {
        out << message << '\n';
    }
}

int Console::askNumber(int min, int max) {
    while (true) {
        const std::optional<int> number = parseNumber(readLine());
        if (!number) {
            error("Please type the number of your choice.");
        } else if (*number < min || *number > max) {
            error("Please choose a number from " + std::to_string(min) + " to " +
                  std::to_string(max) + ".");
        } else {
            return *number;
        }
    }
}

std::set<Allergen> Console::askAllergies() {
    out << "\nAre you allergic to anything? Type all the numbers that apply, e.g. \"1 6\":\n";
    for (const AllergenInfo& info : allergenList()) {
        out << static_cast<int>(info.id) << ") " << info.name;
        if (!info.examples.empty()) {
            out << " (" << info.examples << ")";
        }
        out << '\n';
    }
    out << "0) No, I don't have any allergies\n";
    while (true) {
        if (std::optional<std::set<Allergen>> allergies = parseAllergies(readLine())) {
            return *allergies;
        }
        error("Please type numbers from 1 to " + std::to_string(allergenList().size()) +
              ", or 0 for no allergies.");
    }
}

std::optional<Order> takeOrder(Console& console, const std::vector<Course>& menu) {
    Order order;
    order.allergies = console.askAllergies();
    for (const Course& course : menu) {
        const std::vector<Dish> dishes = course.safeDishes(order.allergies);
        console.out << '\n' << course.question << '\n';
        if (dishes.empty()) {
            if (!course.optional) {
                console.out << "Sorry, every " << lower(course.title)
                            << " we have contains something you are allergic to.\n";
                return std::nullopt;
            }
            console.out << "Sorry, nothing here is safe for you, so we will skip it.\n";
            order.choices.push_back({course.title, std::nullopt});
            continue;
        }
        for (std::size_t i = 0; i < dishes.size(); ++i) {
            console.out << i + 1 << ") " << priceLine(dishes[i].name, dishes[i].price) << '\n';
        }
        if (course.optional) {
            console.out << "0) No, thanks\n";
        }
        const std::size_t hidden = course.dishes.size() - dishes.size();
        if (hidden > 0) {
            console.out << "(" << hidden << (hidden == 1 ? " dish is" : " dishes are")
                        << " hidden because of your allergies)\n";
        }
        const int number = console.askNumber(course.optional ? 0 : 1,
                                             static_cast<int>(dishes.size()));
        order.choices.push_back(
            {course.title, number == 0 ? std::nullopt : std::optional<Dish>(dishes[number - 1])});
    }
    return order;
}

int run(std::istream& in, std::ostream& out, const std::filesystem::path& ordersFile,
        bool color) {
    Console console(in, out, color);
    const std::vector<Course> menu = restaurantMenu();
    out << "######################################################\n"
        << "Hello! Welcome to our restaurant \"The Dragon's Soul\".\n"
        << "######################################################\n";
    try {
        while (true) {
            out << "\nWould you like to order something?\n1) Yes\n2) No, thanks\n";
            if (console.askNumber(1, 2) == 2) {
                break;
            }
            const std::optional<Order> order = takeOrder(console, menu);
            if (!order) {
                continue;
            }
            showOrder(out, *order);
            out << "\nPlace this order?\n1) Yes\n2) No, cancel it\n";
            if (console.askNumber(1, 2) == 2) {
                out << "Order cancelled.\n";
                continue;
            }
            if (!saveOrder(ordersFile, *order, menu, currentTime())) {
                console.error("Could not write the order to " + ordersFile.string() + ".");
            }
            out << "Thank you! Your order is on its way.\n";
        }
    } catch (const EndOfInput&) {
    }
    out << "Thank you! Good bye and have a nice day! Come back again!\n";
    return 0;
}
