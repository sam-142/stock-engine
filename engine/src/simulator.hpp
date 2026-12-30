#pragma once

#include "launch.hpp"

#include <array>
#include <random>

struct SimulatedLaunch {
    Launch launch;              // what the shop would see
    std::array<int, K> wanted;  // what customers came for, including those who left empty-handed
};

// Each customer arrives at a random minute wanting one size, chosen with chances
// proportional to `shares`. They buy it if it is in stock and otherwise leave: nobody
// settles for another size. Most arrive early, roughly as in the real launches.
SimulatedLaunch simulate_launch(std::mt19937& rng, int customers,
                                const std::array<double, K>& shares,
                                const std::array<int, K>& stock);
