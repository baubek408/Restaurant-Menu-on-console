#include "console.hpp"

#include <termios.h>
#include <unistd.h>

#include <charconv>
#include <istream>
#include <ostream>
#include <sstream>

#include "csv.hpp"

namespace {

bool isBack(const std::string& answer) {
    const std::string word = lower(trim(answer));
    return word == "b" || word == "back";
}

// Switches the terminal echo off while it exists, and back on afterwards, even on errors.
class HiddenInput {
public:
    explicit HiddenInput(bool enabled) {
        if (enabled && tcgetattr(STDIN_FILENO, &saved_) == 0) {
            termios silent = saved_;
            silent.c_lflag &= ~static_cast<tcflag_t>(ECHO);
            active_ = tcsetattr(STDIN_FILENO, TCSAFLUSH, &silent) == 0;
        }
    }
    ~HiddenInput() {
        if (active_) {
            tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved_);
        }
    }
    HiddenInput(const HiddenInput&) = delete;
    HiddenInput& operator=(const HiddenInput&) = delete;

private:
    termios saved_{};
    bool active_ = false;
};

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
    int count = 0;
    std::string word;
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

Console::Console(std::istream& in, std::ostream& out, bool color, bool hideSecrets)
    : out(out), in_(in), color_(color), hideSecrets_(hideSecrets) {}

std::string Console::readLine(const std::string& prompt) {
    out << prompt << std::flush;
    std::string line;
    if (!std::getline(in_, line)) {
        out << '\n';
        throw EndOfInput{};
    }
    return line;
}

std::string Console::readSecret(const std::string& prompt) {
    std::string line;
    {
        const HiddenInput hidden(hideSecrets_);
        line = readLine(prompt);
    }
    if (hideSecrets_) {
        out << '\n';  // the Enter key was not echoed either
    }
    return trim(line);
}

void Console::error(const std::string& message) {
    if (color_) {
        out << "\033[31m" << message << "\033[0m\n";
    } else {
        out << message << '\n';
    }
}

std::optional<int> Console::askNumberOrBack(int min, int max) {
    while (true) {
        const std::string answer = readLine();
        if (isBack(answer)) {
            return std::nullopt;
        }
        const std::optional<int> number = parseNumber(answer);
        if (!number) {
            error("Please type the number of your choice, or b to go back.");
        } else if (*number < min || *number > max) {
            error("Please choose a number from " + std::to_string(min) + " to " +
                  std::to_string(max) + ".");
        } else {
            return *number;
        }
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

std::optional<std::set<Allergen>> Console::askAllergies() {
    out << "\nAre you allergic to anything? Type all the numbers that apply, e.g. \"1 6\":\n";
    for (const AllergenInfo& info : allergenList()) {
        out << static_cast<int>(info.id) << ") " << info.name;
        if (!info.examples.empty()) {
            out << " (" << info.examples << ")";
        }
        out << '\n';
    }
    out << "0) No, I don't have any allergies\n"
        << "b) Back\n";
    while (true) {
        const std::string answer = readLine();
        if (isBack(answer)) {
            return std::nullopt;
        }
        if (std::optional<std::set<Allergen>> allergies = parseAllergies(answer)) {
            return allergies;
        }
        error("Please type numbers from 1 to " + std::to_string(allergenList().size()) +
              ", 0 for no allergies, or b to go back.");
    }
}
