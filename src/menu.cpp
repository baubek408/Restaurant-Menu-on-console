#include "menu.hpp"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <sstream>

#include "csv.hpp"

namespace {

constexpr int kMaxPrice = 100000;

std::vector<std::string> splitAllergens(const std::string& cell) {
    std::string spaced = cell;
    std::replace(spaced.begin(), spaced.end(), ';', '\n');
    std::replace(spaced.begin(), spaced.end(), ',', '\n');
    std::istringstream parts(spaced);
    std::vector<std::string> names;
    std::string part;
    while (std::getline(parts, part)) {
        if (!trim(part).empty()) {
            names.push_back(trim(part));
        }
    }
    return names;
}

std::string knownAllergens() {
    std::string names;
    for (const AllergenInfo& info : allergenList()) {
        names += (names.empty() ? "" : ", ") + info.name;
    }
    return names;
}

}  // namespace

const std::vector<AllergenInfo>& allergenList() {
    static const std::vector<AllergenInfo> list = {
        {Allergen::Wheat, "Wheat", ""},
        {Allergen::Eggs, "Eggs", ""},
        {Allergen::Fish, "Fish", "e.g. bass, flounder, cod"},
        {Allergen::Crustaceans, "Crustacean shellfish", "e.g. crab, lobster, shrimp"},
        {Allergen::TreeNuts, "Tree nuts", "e.g. almonds, walnuts, pecans"},
        {Allergen::Peanuts, "Peanuts", ""},
        {Allergen::Soy, "Soybeans", ""},
    };
    return list;
}

std::string allergenName(Allergen allergen) {
    for (const AllergenInfo& info : allergenList()) {
        if (info.id == allergen) {
            return info.name;
        }
    }
    return "Unknown";
}

std::optional<Allergen> findAllergen(const std::string& name) {
    for (const AllergenInfo& info : allergenList()) {
        if (lower(info.name) == lower(trim(name))) {
            return info.id;
        }
    }
    return std::nullopt;
}

bool Dish::isSafeFor(const std::set<Allergen>& allergies) const {
    return std::none_of(allergens.begin(), allergens.end(),
                        [&](Allergen allergen) { return allergies.count(allergen) > 0; });
}

std::string Course::question() const {
    return required ? "Choose your " + lower(title) + ":" : "Would you like " + lower(title) + "?";
}

std::vector<Dish> Course::safeDishes(const std::set<Allergen>& allergies) const {
    std::vector<Dish> safe;
    std::copy_if(dishes.begin(), dishes.end(), std::back_inserter(safe),
                 [&](const Dish& dish) { return dish.isSafeFor(allergies); });
    return safe;
}

std::vector<Course> parseMenu(const std::string& text, const std::string& source) {
    const CsvTable table = parseCsv(text, source);
    if (table.rows.empty() || lower(trim(table.rows[0].cells[0])) != "course") {
        throw FileError(source +
                        ": the first line must be the header "
                        "Course, Required, Dish, Price, Allergens.");
    }

    std::vector<Course> menu;
    for (std::size_t r = 1; r < table.rows.size(); ++r) {
        const CsvRow& row = table.rows[r];
        const auto fail = [&](const std::string& problem) {
            throw FileError(source + ", line " + std::to_string(row.line) + ": " + problem);
        };
        std::vector<std::string> cells = row.cells;
        cells.resize(std::max<std::size_t>(cells.size(), 5));
        for (std::size_t extra = 5; extra < cells.size(); ++extra) {
            if (!trim(cells[extra]).empty()) {
                fail("expected 5 columns: Course, Required, Dish, Price, Allergens.");
            }
        }

        const std::string title = trim(cells[0]);
        const std::string required = lower(trim(cells[1]));
        const std::string name = trim(cells[2]);
        const std::string priceText = trim(cells[3]);
        if (title.empty()) {
            fail("the course is empty.");
        }
        if (required != "yes" && required != "no") {
            fail("Required must be yes or no, not '" + trim(cells[1]) + "'.");
        }
        if (name.empty()) {
            fail("the dish name is empty.");
        }
        if (name.find(';') != std::string::npos) {
            fail("a dish name cannot contain ';'.");
        }
        int price = -1;
        const char* last = priceText.data() + priceText.size();
        const auto [end, error] = std::from_chars(priceText.data(), last, price);
        if (priceText.empty() || error != std::errc() || end != last || price < 0 ||
            price > kMaxPrice) {
            fail("the price '" + priceText + "' must be a whole number of Kč from 0 to " +
                 std::to_string(kMaxPrice) + ".");
        }
        Dish dish{name, price, {}};
        for (const std::string& allergenText : splitAllergens(cells[4])) {
            const std::optional<Allergen> allergen = findAllergen(allergenText);
            if (!allergen) {
                fail("unknown allergen '" + allergenText + "'. Known: " + knownAllergens() + ".");
            }
            dish.allergens.insert(*allergen);
        }

        auto course = std::find_if(menu.begin(), menu.end(), [&](const Course& c) {
            return lower(c.title) == lower(title);
        });
        if (course == menu.end()) {
            menu.push_back({title, required == "yes", {}});
            course = std::prev(menu.end());
        } else if (course->required != (required == "yes")) {
            fail("Required must be the same for every dish of '" + course->title + "'.");
        }
        const bool duplicate = std::any_of(
            course->dishes.begin(), course->dishes.end(),
            [&](const Dish& other) { return lower(other.name) == lower(name); });
        if (duplicate) {
            fail("'" + name + "' is already in '" + course->title + "'.");
        }
        course->dishes.push_back(dish);
    }
    if (menu.empty()) {
        throw FileError(source + ": the menu has no dishes.");
    }
    return menu;
}

std::vector<Course> loadMenu(const std::filesystem::path& file) {
    return parseMenu(readTextFile(file), file.string());
}
