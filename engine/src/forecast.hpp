#pragma once

#include "launch.hpp"

#include <array>
#include <vector>

// How one design sold at one launch, all colours and sizes together.
struct Result { int units; bool sold_out; };   // sold out: at least this many were wanted

// One guess about demand. Launch sizes follow a negative binomial: they average `level`,
// and a smaller `spread` makes them vary more from launch to launch.
struct Belief { double level, spread, weight; };

// What to believe before seeing any results: typically about 50, but 14 or 180 would be
// no great surprise. Each is a middle value and a width on a log scale.
struct Prior { double level = 50, level_sd = 1.0, spread = 8, spread_sd = 0.8; };

// Demand for each size in each imagined launch.
using Futures = std::vector<std::array<int, K>>;

struct Range { int low, middle, high; };       // 80% of launches fall from low to high

// Log of the chance of selling exactly, or at least, this many. Logs avoid tiny numbers
// rounding to zero.
double log_exactly(int units, double level, double spread);
double log_at_least(int units, double level, double spread);

// Draw n guesses, then weight each by how well it explains past results. Weights add up to 1.
std::vector<Belief> learn(const std::vector<Result>& past, int n, unsigned seed, const Prior& start = {});

// Play out n launches, picking guesses by weight and splitting demand by each size's speed.
Futures imagine(const std::vector<Belief>& beliefs, const std::array<double, K>& speeds, int n, unsigned seed);

Range range_of(std::vector<int> values);
Range total_range(const Futures& futures);
Range size_range(const Futures& futures, int size);
