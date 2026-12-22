#include "menu.hpp"

#include <algorithm>
#include <iterator>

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

bool Dish::isSafeFor(const std::set<Allergen>& allergies) const {
    return std::none_of(allergens.begin(), allergens.end(),
                        [&](Allergen allergen) { return allergies.count(allergen) > 0; });
}

std::vector<Dish> Course::safeDishes(const std::set<Allergen>& allergies) const {
    std::vector<Dish> safe;
    std::copy_if(dishes.begin(), dishes.end(), std::back_inserter(safe),
                 [&](const Dish& dish) { return dish.isSafeFor(allergies); });
    return safe;
}

std::vector<Course> restaurantMenu() {
    using A = Allergen;
    return {
        {"Base", "Let's choose your base:", false,
         {
             {"Egg noodles", 75, {A::Wheat, A::Eggs}},
             {"Rice noodles", 75, {}},
             {"Whole-wheat noodles", 70, {A::Wheat}},
             {"Udon noodles", 80, {A::Wheat}},
             {"Fried jasmine rice", 70, {}},
             {"Fried whole-wheat rice", 80, {A::Wheat}},
         }},
        {"Meat", "Got it! And now the meat:", false,
         {
             {"Tofu", 35, {A::Soy}},
             {"Beef", 45, {}},
             {"Chicken", 35, {}},
             {"Duck", 45, {}},
             {"Shrimps", 50, {A::Crustaceans}},
             {"Salmon", 50, {A::Fish}},
         }},
        {"Vegetables", "OK! Would you like some vegetables?", true,
         {
             {"Mushrooms", 15, {}},
             {"Bell pepper", 17, {}},
             {"Broccoli", 13, {}},
             {"Green beans", 10, {}},
             {"Corn", 18, {}},
         }},
        {"Sauce", "And the last one: a sauce?", true,
         {
             {"Teriyaki", 10, {A::Soy, A::Wheat}},
             {"Pad Thai", 10, {A::Fish}},
             {"Sweet chilli & soy sauce", 10, {A::Soy, A::Wheat}},
             {"Peanut sauce", 10, {A::Peanuts}},
             {"Thai", 10, {}},
         }},
    };
}
