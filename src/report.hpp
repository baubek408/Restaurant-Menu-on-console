#pragma once

#include <string>
#include <utility>
#include <vector>

#include "order.hpp"

// Sales figures for staff, built from the saved orders.
struct Report {
    int orders = 0;
    int dishes = 0;
    int revenue = 0;  // Kč
    std::vector<std::pair<std::string, int>> topItems;   // most ordered first
    std::vector<std::pair<std::string, int>> allergies;  // most common first
};

// Only orders whose time starts with `datePrefix` ("2026-12-22"); "" means all of them.
Report makeReport(const std::vector<OrderRecord>& records, const std::string& datePrefix);
std::string formatReport(const Report& report, const std::string& title);

std::string today();  // local date, "YYYY-MM-DD"
std::string now();    // local time, "YYYY-MM-DD HH:MM:SS"
