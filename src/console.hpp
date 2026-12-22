#pragma once

#include <iosfwd>
#include <optional>
#include <set>
#include <string>

#include "menu.hpp"

// Thrown when the input ends (Ctrl+D or end of a file), so the program can say goodbye.
struct EndOfInput {};

// A whole number, or nothing if the text is not exactly one (spaces around are fine).
std::optional<int> parseNumber(const std::string& text);

// "1 6" or "1, 6" -> {Wheat, Peanuts}; "0" -> no allergies; nothing if the input is invalid.
std::optional<std::set<Allergen>> parseAllergies(const std::string& text);

class Console {
public:
    // hideSecrets: switch off the terminal echo while a PIN is typed.
    Console(std::istream& in, std::ostream& out, bool color, bool hideSecrets);

    std::string readLine(const std::string& prompt = "> ");
    std::string readSecret(const std::string& prompt);
    void error(const std::string& message);

    int askNumber(int min, int max);
    // Like askNumber, but "b" means "go back": then the result is empty.
    std::optional<int> askNumberOrBack(int min, int max);
    // Empty result: the customer typed "b" to go back.
    std::optional<std::set<Allergen>> askAllergies();

    std::ostream& out;

private:
    std::istream& in_;
    bool color_;
    bool hideSecrets_;
};
