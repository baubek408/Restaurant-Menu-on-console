#pragma once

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

struct Dish {
    std::string name;
    int price;  // in Kč
    std::set<Allergen> allergens;

    bool isSafeFor(const std::set<Allergen>& allergies) const;
};

// One step of the order: base, meat, vegetables or sauce.
struct Course {
    std::string title;
    std::string question;
    bool optional;  // the customer may skip it
    std::vector<Dish> dishes;

    std::vector<Dish> safeDishes(const std::set<Allergen>& allergies) const;
};

std::vector<Course> restaurantMenu();
