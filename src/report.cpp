#include "report.hpp"

#include <algorithm>
#include <ctime>
#include <map>
#include <set>
#include <sstream>

namespace {

constexpr std::size_t kTopItems = 5;
constexpr std::size_t kNameWidth = 30;

std::vector<std::pair<std::string, int>> sortedByCount(const std::map<std::string, int>& counts) {
    std::vector<std::pair<std::string, int>> sorted(counts.begin(), counts.end());
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const auto& a, const auto& b) { return a.second > b.second; });
    return sorted;
}

std::string formatTime(const char* format) {
    const std::time_t current = std::time(nullptr);
    std::tm local{};
    localtime_r(&current, &local);
    char buffer[32];
    std::strftime(buffer, sizeof buffer, format, &local);
    return buffer;
}

}  // namespace

Report makeReport(const std::vector<OrderRecord>& records, const std::string& datePrefix) {
    Report report;
    std::set<int> orders;
    std::map<std::string, int> items;
    std::map<std::string, int> allergies;
    for (const OrderRecord& record : records) {
        if (record.time.compare(0, datePrefix.size(), datePrefix) != 0) {
            continue;
        }
        orders.insert(record.order);
        ++report.dishes;
        report.revenue += record.price;
        for (const std::string& item : record.items) {
            ++items[item];
        }
        for (const std::string& allergy : record.allergies) {
            ++allergies[allergy];
        }
    }
    report.orders = static_cast<int>(orders.size());
    report.topItems = sortedByCount(items);
    if (report.topItems.size() > kTopItems) {
        report.topItems.resize(kTopItems);
    }
    report.allergies = sortedByCount(allergies);
    return report;
}

std::string formatReport(const Report& report, const std::string& title) {
    std::ostringstream out;
    out << "\n" << title << "\n" << std::string(title.size(), '-') << "\n";
    if (report.orders == 0) {
        out << "No orders yet.\n";
        return out.str();
    }
    out << "Orders:  " << report.orders << " (" << report.dishes
        << (report.dishes == 1 ? " dish)\n" : " dishes)\n")
        << "Revenue: " << report.revenue << " Kč\n"
        << "Average: " << report.revenue / report.orders << " Kč per order\n"
        << "\nMost ordered:\n";
    for (const auto& [item, count] : report.topItems) {
        const std::size_t dots = item.size() < kNameWidth ? kNameWidth - item.size() : 1;
        out << "  " << item << " " << std::string(dots, '.') << " " << count << "×\n";
    }
    out << "\nAllergies asked for:\n";
    if (report.allergies.empty()) {
        out << "  none\n";
    }
    for (const auto& [allergy, count] : report.allergies) {
        out << "  " << allergy << ": " << count << (count == 1 ? " dish\n" : " dishes\n");
    }
    return out.str();
}

std::string today() { return formatTime("%Y-%m-%d"); }

std::string now() { return formatTime("%Y-%m-%d %H:%M:%S"); }
