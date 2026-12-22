#include <unistd.h>

#include <iostream>

#include "restaurant.hpp"

// Usage: ./restaurant [orders file]   (default: orders.csv in the current folder)
int main(int argc, char** argv) {
    const std::filesystem::path ordersFile = argc > 1 ? argv[1] : "orders.csv";
    return run(std::cin, std::cout, ordersFile, isatty(STDOUT_FILENO) != 0);
}
