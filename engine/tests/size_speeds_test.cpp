#include "simulator.hpp"
#include "size_speeds.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <stdexcept>

using Catch::Matchers::WithinAbs;

const std::array<double, K> SHARES = {0.15, 0.25, 0.30, 0.20, 0.10};

TEST_CASE("speeds recover the true sizes where sales totals do not") {
    // 5,000 small launches with too many XS and too few M.
    std::mt19937 rng(1);
    std::vector<Launch> launches;
    std::array<double, K> sold{};
    double total = 0;
    for (int i = 0; i < 5000; ++i) {
        launches.push_back(simulate_launch(rng, 60, SHARES, {14, 10, 8, 8, 4}).launch);
        for (const Sale& sale : launches.back().sales) ++sold[sale.size], ++total;
    }
    const auto speed = size_speeds(launches);
    for (int k = 0; k < K; ++k) CHECK_THAT(speed[k], WithinAbs(SHARES[k], 0.01));
    CHECK(sold[2] / total < 0.25);   // M really is 30%
}

TEST_CASE("when nothing sells out, speeds are the sales totals") {
    Launch launch{{}, {NEVER, NEVER, NEVER, NEVER, NEVER}};
    const std::array<int, K> sold = {3, 5, 7, 4, 0};
    for (int k = 0; k < K; ++k)
        for (int i = 0; i < sold[k]; ++i) launch.sales.push_back({double(i), k});
    const auto speed = size_speeds({launch});
    for (int k = 0; k < K; ++k) CHECK_THAT(speed[k], WithinAbs((sold[k] + 0.5) / (19 + 2.5), 1e-9));
}

TEST_CASE("a size that never sells out is compared with every sale") {
    // S runs out at minute 2. M keeps selling, which says nothing about S.
    const Launch short_launch{{{1, 1}, {1, 2}, {2, 1}, {2, 2}}, {NOT_STOCKED, 2, NEVER, NOT_STOCKED, NOT_STOCKED}};
    Launch longer = short_launch;
    for (int minute = 3; minute < 40; ++minute) longer.sales.push_back({double(minute), 2});
    CHECK_THAT(size_speeds({short_launch})[1], WithinAbs(0.5, 1e-9));
    CHECK_THAT(size_speeds({longer})[1], WithinAbs(0.5, 0.1));   // totals would say 5%
}

TEST_CASE("a size the product does not come in gets nothing") {
    // The polo and shorts have no XS or XL. The design's version gave those two 50% each.
    std::mt19937 rng(2);
    std::vector<Launch> launches;
    for (int i = 0; i < 50; ++i)
        launches.push_back(simulate_launch(rng, 60, {0, 1, 2, 1, 0}, {0, 12, 12, 12, 0}).launch);
    const auto speed = size_speeds(launches);
    CHECK(speed[0] == 0);
    CHECK(speed[4] == 0);
    CHECK_THAT(speed[2], WithinAbs(0.5, 0.03));
    CHECK_THAT(speed[1] + speed[2] + speed[3], WithinAbs(1, 1e-9));
}

TEST_CASE("sales in the same minute are all compared with the same sizes") {
    // M and S both sell at minute 3, and it is the last M. Worked out by hand: with S's share
    // called s, S has 2.5 / (3.5 + 1/s) and M has 2.5 / 3.5, which gives s = 5/14.
    Launch launch{{{1, 2}, {3, 2}, {3, 1}, {5, 1}}, {NOT_STOCKED, 5, 3, NOT_STOCKED, NOT_STOCKED}};
    const auto speed = size_speeds({launch});
    CHECK_THAT(speed[1], WithinAbs(5.0 / 14, 1e-9));
    CHECK_THAT(speed[2], WithinAbs(9.0 / 14, 1e-9));
    std::swap(launch.sales[1], launch.sales[2]);
    CHECK(size_speeds({launch}) == speed);
}

TEST_CASE("no sales means nothing is known") {
    CHECK(size_speeds({}) == std::array<double, K>{});
}

TEST_CASE("a sale after the size sold out is refused") {
    const Launch launch{{{1, 2}, {9, 2}}, {NEVER, NEVER, 5, NEVER, NEVER}};
    CHECK_THROWS_AS(size_speeds({launch}), std::invalid_argument);
}
