#include "simulator.hpp"

#include <algorithm>
#include <cmath>

SimulatedLaunch simulate_launch(std::mt19937& rng, int customers,
                                const std::array<double, K>& shares,
                                const std::array<int, K>& stock) {
    // About a third arrive in the first hour and four fifths in the first day.
    std::lognormal_distribution<double> arrival(std::log(180.0), 2.3);
    std::discrete_distribution<int> choice(shares.begin(), shares.end());

    std::vector<double> minutes(customers);
    for (double& minute : minutes) minute = arrival(rng);
    std::sort(minutes.begin(), minutes.end());

    SimulatedLaunch result{};
    auto left = stock;
    for (int k = 0; k < K; ++k) result.launch.sold_out[k] = stock[k] > 0 ? NEVER : NOT_STOCKED;
    for (double minute : minutes) {
        const int size = choice(rng);
        ++result.wanted[size];
        if (left[size] == 0) continue;
        result.launch.sales.push_back({minute, size});
        if (--left[size] == 0) result.launch.sold_out[size] = minute;
    }
    return result;
}
