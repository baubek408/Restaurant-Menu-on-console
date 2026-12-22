#include <unistd.h>

#include <iostream>
#include <string>

#include "restaurant.hpp"

namespace {

const char* kUsage =
    "Usage: ./restaurant [--menu FILE] [--orders FILE] [--pin-file FILE] [--set-pin]\n"
    "  --menu FILE      dishes, prices and allergens (default: menu.csv)\n"
    "  --orders FILE    where orders are saved (default: orders.csv)\n"
    "  --pin-file FILE  where the staff PIN hash is kept (default: staff_pin.txt)\n"
    "  --set-pin        set or change the staff PIN, then exit\n";

}  // namespace

int main(int argc, char** argv) {
    Settings settings;
    bool setPinOnly = false;
    for (int i = 1; i < argc; ++i) {
        const std::string option = argv[i];
        const bool hasValue = i + 1 < argc;
        if (option == "--menu" && hasValue) {
            settings.menuFile = argv[++i];
        } else if (option == "--orders" && hasValue) {
            settings.ordersFile = argv[++i];
        } else if (option == "--pin-file" && hasValue) {
            settings.pinFile = argv[++i];
        } else if (option == "--set-pin") {
            setPinOnly = true;
        } else {
            std::cerr << kUsage;
            return option == "--help" || option == "-h" ? 0 : 2;
        }
    }

    const bool hideSecrets = isatty(STDIN_FILENO) != 0;
    if (setPinOnly) {
        return runSetPin(std::cin, std::cout, settings, hideSecrets);
    }
    return runRestaurant(std::cin, std::cout, settings, isatty(STDOUT_FILENO) != 0, hideSecrets);
}
