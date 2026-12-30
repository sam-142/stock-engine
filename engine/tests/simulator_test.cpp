#include "simulator.hpp"

#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <numeric>

const std::array<double, K> SHARES = {0.15, 0.25, 0.30, 0.20, 0.10};

TEST_CASE("a launch sells what was wanted, up to the stock") {
    std::mt19937 rng(1);
    const std::array<int, K> stock = {40, 10, 10, 10, 0};
    for (int run = 0; run < 200; ++run) {
        const auto [launch, wanted] = simulate_launch(rng, 100, SHARES, stock);
        CHECK(std::accumulate(wanted.begin(), wanted.end(), 0) == 100);

        std::array<int, K> sold{};
        std::array<double, K> last{};
        double before = 0;
        for (const Sale& sale : launch.sales) {
            CHECK(sale.minute >= before);
            before = last[sale.size] = sale.minute;
            ++sold[sale.size];
        }
        for (int k = 0; k < K; ++k) {
            CHECK(sold[k] == std::min(wanted[k], stock[k]));
            if (stock[k] == 0) CHECK(launch.sold_out[k] == NOT_STOCKED);
            else if (sold[k] == stock[k]) CHECK(launch.sold_out[k] == last[k]);
            else CHECK(launch.sold_out[k] == NEVER);
        }
    }
}

TEST_CASE("the same seed gives the same launch") {
    std::mt19937 a(7), b(7);
    CHECK(simulate_launch(a, 50, SHARES, {9, 9, 9, 9, 9}).wanted ==
          simulate_launch(b, 50, SHARES, {9, 9, 9, 9, 9}).wanted);
}
