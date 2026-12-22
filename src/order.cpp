#include "order.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <sstream>
#include <system_error>

#include "csv.hpp"

namespace {

const std::vector<std::string> kHeader = {"Order", "Time", "Dish", "Allergies", "Items",
                                          "Price (Kč)"};
constexpr std::size_t kReceiptWidth = 44;

std::optional<int> toNumber(const std::string& text) {
    const std::string number = trim(text);
    int value = 0;
    const char* last = number.data() + number.size();
    const auto [end, error] = std::from_chars(number.data(), last, value);
    if (number.empty() || error != std::errc() || end != last) {
        return std::nullopt;
    }
    return value;
}

std::vector<std::string> split(const std::string& text) {
    std::vector<std::string> parts;
    std::istringstream stream(text);
    std::string part;
    while (std::getline(stream, part, ';')) {
        if (!trim(part).empty()) {
            parts.push_back(trim(part));
        }
    }
    return parts;
}

std::string rightAligned(const std::string& left, const std::string& right) {
    // "Kč" is 3 bytes but 2 letters wide; count letters, not bytes.
    const auto width = [](const std::string& s) {
        return static_cast<std::size_t>(
            std::count_if(s.begin(), s.end(), [](char c) { return (c & 0xC0) != 0x80; }));
    };
    const std::size_t used = width(left) + width(right);
    return left + std::string(used < kReceiptWidth ? kReceiptWidth - used : 1, ' ') + right;
}

}  // namespace

int Bowl::price() const {
    int sum = 0;
    for (const Choice& choice : choices) {
        if (choice.dish) {
            sum += choice.dish->price;
        }
    }
    return sum;
}

std::vector<std::string> Bowl::items() const {
    std::vector<std::string> names;
    for (const Choice& choice : choices) {
        if (choice.dish) {
            names.push_back(choice.dish->name);
        }
    }
    return names;
}

int Order::total() const {
    int sum = 0;
    for (const Bowl& bowl : bowls) {
        sum += bowl.price();
    }
    return sum;
}

std::string join(const std::vector<std::string>& parts, const std::string& separator) {
    std::string joined;
    for (const std::string& part : parts) {
        joined += (joined.empty() ? "" : separator) + part;
    }
    return joined;
}

std::string allergyNames(const std::set<Allergen>& allergies) {
    std::vector<std::string> names;
    for (Allergen allergen : allergies) {
        names.push_back(allergenName(allergen));
    }
    return join(names, "; ");
}

std::string priceLine(const std::string& name, int price, std::size_t width) {
    const std::string dots(name.size() < width ? width - name.size() : 1, '.');
    return name + " " + dots + " " + std::to_string(price) + " Kč";
}

std::string receipt(const Order& order) {
    const std::string line(kReceiptWidth, '-');
    std::ostringstream out;
    out << std::string(kReceiptWidth, '=') << '\n'
        << rightAligned("The Dragon's Soul", "Order #" + std::to_string(order.number)) << '\n'
        << order.time << '\n'
        << line << '\n';
    for (std::size_t i = 0; i < order.bowls.size(); ++i) {
        const Bowl& bowl = order.bowls[i];
        out << "Dish " << i + 1;
        if (!bowl.allergies.empty()) {
            out << " (no " << allergyNames(bowl.allergies) << ")";
        }
        out << '\n';
        for (const Choice& choice : bowl.choices) {
            if (choice.dish) {
                out << rightAligned("  " + choice.dish->name,
                                    std::to_string(choice.dish->price) + " Kč")
                    << '\n';
            }
        }
        out << rightAligned("", "Dish total: " + std::to_string(bowl.price()) + " Kč") << '\n';
    }
    out << line << '\n'
        << rightAligned("TOTAL", std::to_string(order.total()) + " Kč") << '\n'
        << std::string(kReceiptWidth, '=') << '\n';
    return out.str();
}

OrdersFile::OrdersFile(std::filesystem::path file) : file_(std::move(file)) {
    std::error_code error;
    if (!std::filesystem::exists(file_, error)) {
        return;
    }
    const std::string source = file_.string();
    const CsvTable table = parseCsv(readTextFile(file_), source);
    if (table.rows.empty()) {
        return;
    }
    delimiter_ = table.delimiter;
    if (table.rows[0].cells.empty() || lower(trim(table.rows[0].cells[0])) != "order") {
        throw FileError(source + " is not an orders file of this program (its first line should be '" +
                        join(kHeader, ",") + "'). Rename it, or start with an empty file.");
    }
    for (std::size_t r = 1; r < table.rows.size(); ++r) {
        const CsvRow& row = table.rows[r];
        const std::optional<int> number = row.cells.size() >= 6 ? toNumber(row.cells[0]) : std::nullopt;
        const std::optional<int> price = row.cells.size() >= 6 ? toNumber(row.cells[5]) : std::nullopt;
        if (!number || !price) {
            throw FileError(source + ", line " + std::to_string(row.line) +
                            ": expected an order number, time, dish number, allergies, items "
                            "and a price.");
        }
        records_.push_back(
            {*number, trim(row.cells[1]), split(row.cells[3]), split(row.cells[4]), *price});
    }
}

int OrdersFile::nextOrderNumber() const {
    int last = 0;
    for (const OrderRecord& record : records_) {
        last = std::max(last, record.order);
    }
    return last + 1;
}

bool OrdersFile::append(const Order& order) {
    std::error_code error;
    const bool isNew = !std::filesystem::exists(file_, error) ||
                       std::filesystem::file_size(file_, error) == 0;
    bool needsNewline = false;
    if (!isNew) {
        std::ifstream existing(file_, std::ios::binary);
        existing.seekg(-1, std::ios::end);
        needsNewline = existing.get() != '\n';
    }
    std::ofstream out(file_, std::ios::app | std::ios::binary);
    if (!out) {
        return false;
    }
    if (needsNewline) {
        out << '\n';
    }
    const auto row = [&](const std::vector<std::string>& cells) {
        std::string text;
        for (std::size_t i = 0; i < cells.size(); ++i) {
            text += (i == 0 ? "" : std::string(1, delimiter_)) + csvField(cells[i], delimiter_);
        }
        out << text << '\n';
    };
    if (isNew) {
        row(kHeader);
    }
    for (std::size_t i = 0; i < order.bowls.size(); ++i) {
        const Bowl& bowl = order.bowls[i];
        row({std::to_string(order.number), order.time, std::to_string(i + 1),
             allergyNames(bowl.allergies), join(bowl.items(), "; "),
             std::to_string(bowl.price())});
    }
    out.flush();
    if (!out) {
        return false;
    }
    for (const Bowl& bowl : order.bowls) {
        std::vector<std::string> allergies;
        for (Allergen allergen : bowl.allergies) {
            allergies.push_back(allergenName(allergen));
        }
        records_.push_back({order.number, order.time, allergies, bowl.items(), bowl.price()});
    }
    return true;
}
