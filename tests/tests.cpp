// Small self-contained tests: run with `make test`.
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "../src/restaurant.hpp"

namespace fs = std::filesystem;

static int checks = 0;
static int failures = 0;

#define CHECK(condition)                                                              \
    do {                                                                              \
        ++checks;                                                                     \
        if (!(condition)) {                                                           \
            ++failures;                                                               \
            std::cerr << __FILE__ << ":" << __LINE__ << ": failed: " #condition "\n"; \
        }                                                                             \
    } while (0)

static bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

static std::string readFile(const fs::path& file) {
    std::ifstream in(file);
    std::stringstream content;
    content << in.rdbuf();
    return content.str();
}

// Run the whole program with scripted typing; return what it printed.
static std::string session(const std::string& typed, const fs::path& ordersFile) {
    std::istringstream in(typed);
    std::ostringstream out;
    CHECK(run(in, out, ordersFile, false) == 0);
    return out.str();
}

static void testNumbers() {
    CHECK(parseNumber("3") == 3);
    CHECK(parseNumber("  4 ") == 4);
    CHECK(!parseNumber(""));
    CHECK(!parseNumber("abc"));
    CHECK(!parseNumber("3x"));
    CHECK(!parseNumber("2.5"));
    CHECK(!parseNumber("99999999999999999999"));
}

static void testAllergyAnswers() {
    using A = Allergen;
    CHECK(parseAllergies("1 6") == std::set<A>({A::Wheat, A::Peanuts}));
    CHECK(parseAllergies("6, 7,6") == std::set<A>({A::Peanuts, A::Soy}));
    CHECK(parseAllergies("0") == std::set<A>());
    CHECK(!parseAllergies(""));
    CHECK(!parseAllergies("8"));
    CHECK(!parseAllergies("0 1"));
    CHECK(!parseAllergies("peanuts"));
}

static void testNoUnsafeDishIsOffered() {
    for (const AllergenInfo& info : allergenList()) {
        for (const Course& course : restaurantMenu()) {
            for (const Dish& dish : course.safeDishes({info.id})) {
                CHECK(dish.allergens.count(info.id) == 0);
            }
        }
    }
    const Course sauces = restaurantMenu().back();
    CHECK(sauces.safeDishes({Allergen::Peanuts}).size() == sauces.dishes.size() - 1);
    CHECK(sauces.safeDishes({}).size() == sauces.dishes.size());
}

static void testCsv() {
    CHECK(csvField("Beef") == "Beef");
    CHECK(csvField("Sweet, sour") == "\"Sweet, sour\"");
    CHECK(csvField("say \"hi\"") == "\"say \"\"hi\"\"\"");

    Order order;
    order.allergies = {Allergen::Soy, Allergen::Wheat};
    order.choices = {{"Base", Dish{"Rice noodles", 75, {}}}, {"Sauce", std::nullopt}};
    CHECK(order.total() == 75);
    CHECK(csvRow(order, "2026-01-01 12:00:00") ==
          "2026-01-01 12:00:00,Wheat; Soybeans,Rice noodles,,75");
}

static void testFullOrderIsSaved(const fs::path& dir) {
    const fs::path file = dir / "orders.csv";
    // Yes; peanut allergy; base 2; meat: "x", 9, then 2; no vegetables;
    // sauce: 5 is out of range (peanut sauce is hidden), then 2; place it; then leave.
    const std::string out = session("1\n6\n2\nx\n9\n2\n0\n5\n2\n1\n2\n", file);
    CHECK(contains(out, "Please type the number of your choice."));
    CHECK(contains(out, "Please choose a number from 1 to 6."));
    CHECK(contains(out, "Please choose a number from 0 to 4."));
    CHECK(contains(out, "(1 dish is hidden because of your allergies)"));
    CHECK(!contains(out, "Peanut sauce"));
    CHECK(contains(out, "Total: 130 Kč"));
    CHECK(contains(out, "Your order is on its way."));
    CHECK(contains(out, "Good bye"));

    const std::string csv = readFile(file);
    CHECK(contains(csv, "Time,Allergies,Base,Meat,Vegetables,Sauce,Total (Kč)\n"));
    CHECK(contains(csv, ",Peanuts,Rice noodles,Beef,,Pad Thai,130\n"));

    // A second order is added below the first one, without a second header.
    session("1\n0\n1\n1\n1\n1\n1\n2\n", file);
    const std::string both = readFile(file);
    CHECK(contains(both, ",Pad Thai,130\n"));
    CHECK(contains(both, ",,Egg noodles,Tofu,Mushrooms,Teriyaki,135\n"));
    CHECK(both.find("Time,") == both.rfind("Time,"));
}

static void testCancelledOrderIsNotSaved(const fs::path& dir) {
    const fs::path file = dir / "cancelled.csv";
    const std::string out = session("1\n0\n1\n1\n0\n0\n2\n2\n", file);
    CHECK(contains(out, "Order cancelled."));
    CHECK(!fs::exists(file));
}

static void testEndOfInputSaysGoodbye(const fs::path& dir) {
    const fs::path file = dir / "unfinished.csv";
    const std::string out = session("1\n0\n1\n", file);
    CHECK(contains(out, "Good bye"));
    CHECK(!fs::exists(file));
}

static void testNothingSafeInRequiredCourse() {
    const std::vector<Course> menu = {
        {"Base", "Base:", false, {{"Udon noodles", 80, {Allergen::Wheat}}}},
    };
    std::istringstream in("1\n");
    std::ostringstream out;
    Console console(in, out, false);
    CHECK(!takeOrder(console, menu));
    CHECK(contains(out.str(), "every base we have contains something you are allergic to"));
}

int main() {
    const fs::path dir = fs::temp_directory_path() / "restaurant-menu-tests";
    fs::remove_all(dir);
    fs::create_directories(dir);

    testNumbers();
    testAllergyAnswers();
    testNoUnsafeDishIsOffered();
    testCsv();
    testFullOrderIsSaved(dir);
    testCancelledOrderIsNotSaved(dir);
    testEndOfInputSaysGoodbye(dir);
    testNothingSafeInRequiredCourse();

    fs::remove_all(dir);
    std::cout << checks - failures << " of " << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
