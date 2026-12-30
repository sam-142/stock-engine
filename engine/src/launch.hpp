#pragma once

#include <array>
#include <limits>
#include <string_view>
#include <vector>

inline constexpr int K = 5;   // number of sizes
inline constexpr std::array<std::string_view, K> SIZE_NAMES = {"XS", "S", "M", "L", "XL"};

// Special values for the minute a size sold out.
inline constexpr double NEVER = std::numeric_limits<double>::infinity();   // still in stock at the end
inline constexpr double NOT_STOCKED = -1;                                  // never on sale in this size

struct Sale { double minute; int size; };

// One design in one colour at one launch: the sizes a customer was choosing between.
struct Launch {
    std::vector<Sale> sales;
    std::array<double, K> sold_out;   // minute of each size's last sale before it ran out
};
