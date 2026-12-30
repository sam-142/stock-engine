#include "forecast.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>
#include <stdexcept>

double log_exactly(int units, double level, double spread) {
    return std::lgamma(units + spread) - std::lgamma(spread) - std::lgamma(units + 1.0)
         + spread * std::log(spread / (spread + level))
         + units * std::log(level / (spread + level));
}

double log_at_least(int units, double level, double spread) {
    if (units <= 0) return 0;   // certain
    // Add up whichever side of `units` is less likely, so a tiny chance is never the
    // difference between two nearly equal numbers. Each term comes from the one before.
    const double shrink = level / (spread + level);
    double term = 1, sum = 1;
    if (units > level) {        // units, units + 1, ...
        for (int n = units; term > 1e-16 * sum; ++n) {
            term *= (n + spread) / (n + 1) * shrink;
            sum += term;
        }
        return log_exactly(units, level, spread) + std::log(sum);
    }
    for (int n = units - 1; n > 0 && term > 1e-16 * sum; --n) {   // units - 1, units - 2, ... 0
        term *= n / ((n - 1 + spread) * shrink);
        sum += term;
    }
    return std::log1p(-std::exp(log_exactly(units - 1, level, spread)) * sum);
}

std::vector<Belief> learn(const std::vector<Result>& past, int n, unsigned seed, const Prior& start) {
    if (n <= 0) throw std::invalid_argument("at least one guess is needed");
    std::mt19937 rng(seed);
    std::lognormal_distribution<double> level(std::log(start.level), start.level_sd);
    std::lognormal_distribution<double> spread(std::log(start.spread), start.spread_sd);

    std::vector<Belief> guesses(n);
    for (Belief& g : guesses) {
        g.level = level(rng);
        g.spread = spread(rng);
        g.weight = 0;           // a log score for now
        for (const Result& p : past)
            g.weight += p.sold_out ? log_at_least(p.units, g.level, g.spread)
                                   : log_exactly(p.units, g.level, g.spread);
    }

    // Measure scores against the best one, or every weight could round to zero.
    double top = guesses.front().weight, total = 0;
    for (const Belief& g : guesses) top = std::max(top, g.weight);
    for (Belief& g : guesses) total += g.weight = std::exp(g.weight - top);
    for (Belief& g : guesses) g.weight /= total;
    return guesses;
}

Futures imagine(const std::vector<Belief>& beliefs, const std::array<double, K>& speeds, int n, unsigned seed) {
    if (beliefs.empty() || n <= 0) throw std::invalid_argument("nothing to imagine from");
    if (std::abs(std::accumulate(speeds.begin(), speeds.end(), 0.0) - 1) > 1e-6)
        throw std::invalid_argument("size speeds must add up to 1");

    std::vector<double> weights;
    weights.reserve(beliefs.size());
    for (const Belief& b : beliefs) weights.push_back(b.weight);
    std::mt19937 rng(seed);
    std::discrete_distribution<int> pick(weights.begin(), weights.end());

    Futures futures(n);
    for (auto& demand : futures) {
        demand.fill(0);
        const Belief& b = beliefs[pick(rng)];
        // A negative binomial is a Poisson count whose average is itself random. Giving each
        // size its share of that average is the same as splitting the total customer by customer.
        const double average = std::gamma_distribution<double>(b.spread, b.level / b.spread)(rng);
        for (int k = 0; k < K; ++k)
            if (average * speeds[k] > 0)
                demand[k] = std::poisson_distribution<int>(average * speeds[k])(rng);
    }
    return futures;
}

Range range_of(std::vector<int> values) {
    if (values.empty()) throw std::invalid_argument("no values to take a range of");
    std::sort(values.begin(), values.end());
    const auto at = [&](double share) { return values[static_cast<std::size_t>(share * (values.size() - 1))]; };
    return {at(0.1), at(0.5), at(0.9)};
}

Range total_range(const Futures& futures) {
    std::vector<int> totals;
    totals.reserve(futures.size());
    for (const auto& demand : futures) totals.push_back(std::accumulate(demand.begin(), demand.end(), 0));
    return range_of(std::move(totals));
}

Range size_range(const Futures& futures, int size) {
    std::vector<int> values;
    values.reserve(futures.size());
    for (const auto& demand : futures) values.push_back(demand[size]);
    return range_of(std::move(values));
}
