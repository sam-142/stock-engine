#include "forecast.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <numeric>
#include <random>
#include <stdexcept>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

const std::array<double, K> SHARES = {0.15, 0.25, 0.30, 0.20, 0.10};

int draw(std::mt19937& rng, double level, double spread) {
    return std::poisson_distribution<int>(std::gamma_distribution<double>(spread, level / spread)(rng))(rng);
}

double mean_level(const std::vector<Belief>& beliefs) {
    double mean = 0;
    for (const Belief& b : beliefs) mean += b.weight * b.level;
    return mean;
}

TEST_CASE("chances match the simple formula when spread is 1") {
    // With spread 1, P(exactly n) = (1 - q) q^n and P(at least n) = q^n, where q = level / (1 + level).
    for (double level : {0.5, 20.0, 80.0, 3000.0}) {
        const double q = level / (1 + level);
        for (int n : {0, 1, 5, 80, 400}) {
            CHECK_THAT(log_exactly(n, level, 1), WithinAbs(std::log(1 - q) + n * std::log(q), 1e-8));
            CHECK_THAT(log_at_least(n, level, 1), WithinAbs(n * std::log(q), 1e-8));
        }
    }
}

TEST_CASE("chances add up") {
    for (double level : {3.0, 75.0, 900.0})
        for (double spread : {0.4, 8.0, 250.0}) {
            double total = 0;
            for (int n = 0; n < 40000; ++n) total += std::exp(log_exactly(n, level, spread));
            CHECK_THAT(total, WithinAbs(1, 1e-6));
            // Includes the point where log_at_least changes sides.
            for (int n : {0, 1, 2, 3, 4, 50, 74, 75, 76, 899, 900, 901})
                CHECK_THAT(std::exp(log_at_least(n, level, spread)) - std::exp(log_at_least(n + 1, level, spread)),
                           WithinAbs(std::exp(log_exactly(n, level, spread)), 1e-9));
        }
}

TEST_CASE("very unlikely results still get a usable score") {
    CHECK(std::isfinite(log_at_least(5000, 2, 50)));
    CHECK(log_at_least(5000, 2, 50) < log_at_least(4000, 2, 50));
    CHECK(std::isfinite(log_at_least(1, 5000, 300)));
}

TEST_CASE("learning finds the true level from many results") {
    std::mt19937 rng(3);
    std::vector<Result> past;
    for (int i = 0; i < 60; ++i) past.push_back({draw(rng, 120, 8), false});
    const auto beliefs = learn(past, 200000, 1);
    double total = 0;
    for (const Belief& b : beliefs) total += b.weight;
    CHECK_THAT(total, WithinAbs(1, 1e-9));
    CHECK_THAT(mean_level(beliefs), WithinRel(120, 0.12));
}

TEST_CASE("selling out raises the forecast") {
    const double stock_left = mean_level(learn({{80, false}, {80, false}}, 100000, 1));
    const double sold_out = mean_level(learn({{80, true}, {80, true}}, 100000, 1));
    CHECK(sold_out > 1.2 * stock_left);
}

TEST_CASE("imagined launches have the right size, variety and split") {
    const auto futures = imagine({{80, 8, 1}}, SHARES, 200000, 1);
    double sum = 0, squares = 0;
    std::array<double, K> by_size{};
    for (const auto& demand : futures) {
        const double total = std::accumulate(demand.begin(), demand.end(), 0);
        sum += total;
        squares += total * total;
        for (int k = 0; k < K; ++k) by_size[k] += demand[k];
    }
    const double mean = sum / futures.size();
    CHECK_THAT(mean, WithinRel(80, 0.01));
    CHECK_THAT(squares / futures.size() - mean * mean, WithinRel(80 + 80 * 80 / 8.0, 0.03));
    for (int k = 0; k < K; ++k) CHECK_THAT(by_size[k] / sum, WithinAbs(SHARES[k], 0.003));
}

TEST_CASE("a size with no speed is never wanted") {
    const auto futures = imagine({{80, 8, 1}}, {0, 0.3, 0.4, 0.3, 0}, 5000, 1);
    CHECK(size_range(futures, 0).high == 0);
    CHECK(size_range(futures, 4).high == 0);
}

TEST_CASE("the same seed gives the same forecast") {
    const auto once = [] { return imagine(learn({{90, false}}, 5000, 4), SHARES, 5000, 5); };
    CHECK(once() == once());
}

TEST_CASE("speeds that do not add up are refused") {
    CHECK_THROWS_AS(imagine({{80, 8, 1}}, {}, 10, 1), std::invalid_argument);
}

TEST_CASE("80% ranges hold the answer about 80% of the time") {
    // Invent a shop, show the engine three of its launches (the third may sell out), and see
    // whether the fourth lands in the forecast range. This tests every step together.
    std::mt19937 rng(11);
    const Prior start;
    std::lognormal_distribution<double> level(std::log(start.level), start.level_sd);
    std::lognormal_distribution<double> spread(std::log(start.spread), start.spread_sd);
    const int shops = 1000;
    int inside = 0;
    for (int shop = 0; shop < shops; ++shop) {
        const double true_level = level(rng), true_spread = spread(rng);
        std::vector<Result> past;
        for (int i = 0; i < 2; ++i) past.push_back({draw(rng, true_level, true_spread), false});
        const int wanted = draw(rng, true_level, true_spread), stock = 60;
        past.push_back({std::min(wanted, stock), wanted >= stock});
        const Range r = total_range(imagine(learn(past, 10000, shop), SHARES, 4000, shop + 1));
        const int next = draw(rng, true_level, true_spread);
        inside += r.low <= next && next <= r.high;
    }
    INFO(inside << " of " << shops);
    CHECK(inside > 0.77 * shops);
    CHECK(inside < 0.86 * shops);   // whole numbers make the ranges hold slightly more than 80%
}
