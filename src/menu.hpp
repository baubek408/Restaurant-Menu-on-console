#pragma once

#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

// Numbered the way customers see them in the allergy question.
enum class Allergen { Wheat = 1, Eggs, Fish, Crustaceans, TreeNuts, Peanuts, Soy };

struct AllergenInfo {
    Allergen id;
    std::string name;
    std::string examples;
};

const std::vector<AllergenInfo>& allergenList();
std::string allergenName(Allergen allergen);
std::optional<Allergen> findAllergen(const std::string& name);  // ignores case

struct Dish {
    std::string name;
    int price;  // in Kč
    std::set<Allergen> allergens;

    bool isSafeFor(const std::set<Allergen>& allergies) const;
};

// One step of building a dish: base, meat, vegetables, sauce...
struct Course {
    std::string title;
    bool required;  // false: the customer may skip it
    std::vector<Dish> dishes;

    std::string question() const;
    std::vector<Dish> safeDishes(const std::set<Allergen>& allergies) const;
};

// Read the menu from CSV text with the columns Course, Required, Dish, Price, Allergens.
// Courses are asked in the order they first appear. Throws FileError naming
// `source` and the line for anything the owner has to fix.
std::vector<Course> parseMenu(const std::string& text, const std::string& source);
std::vector<Course> loadMenu(const std::filesystem::path& file);
