#pragma once

#include "launch.hpp"

#include <array>
#include <vector>

// How fast each size sells, as shares that add up to 1. Every sale is compared only with
// the sizes still in stock at that moment, so a size is not marked down for running out.
// A size that was never in stock during a sale gets 0, meaning "nothing known".
// Throws std::invalid_argument if a size sells after it sold out.
std::array<double, K> size_speeds(const std::vector<Launch>& launches, int max_rounds = 500);
