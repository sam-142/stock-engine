#include "size_speeds.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

std::array<double, K> size_speeds(const std::vector<Launch>& launches, int max_rounds) {
    // Sales made while the same sizes were in stock all add the same amount, so count
    // them together. Bit k of a set is on when size k was in stock.
    std::array<double, 1 << K> sales_with{};
    std::array<double, K> sold{};
    unsigned ever_in_stock = 0;
    for (const Launch& launch : launches) {
        for (const Sale& sale : launch.sales) {
            unsigned in_stock = 0;
            for (int k = 0; k < K; ++k)
                if (sale.minute <= launch.sold_out[k]) in_stock |= 1u << k;
            if (!(in_stock >> sale.size & 1u))
                throw std::invalid_argument("a size sold after it had sold out");
            ++sales_with[in_stock];
            ++sold[sale.size];
            ever_in_stock |= in_stock;
        }
    }

    // Sizes never on sale must be left out completely. Otherwise the half sale below, set
    // against almost no chances to sell, would make them look like the fastest of all.
    std::array<double, K> speed{};
    if (ever_in_stock == 0) return speed;
    const auto known = [&](int k) { return (ever_in_stock >> k & 1u) != 0; };
    for (int k = 0; k < K; ++k)
        if (known(k)) speed[k] = 1.0 / K;

    for (int round = 0; round < max_rounds; ++round) {
        std::array<double, K> chances;
        chances.fill(0.5);
        for (unsigned set = 1; set < sales_with.size(); ++set) {
            if (sales_with[set] == 0) continue;
            double in_stock = 0;
            for (int k = 0; k < K; ++k) if (set >> k & 1u) in_stock += speed[k];
            for (int k = 0; k < K; ++k) if (set >> k & 1u) chances[k] += sales_with[set] / in_stock;
        }
        std::array<double, K> next{};
        double total = 0;
        for (int k = 0; k < K; ++k)
            if (known(k)) total += next[k] = (sold[k] + 0.5) / chances[k];   // half a sale each, so none is zero
        double change = 0;
        for (int k = 0; k < K; ++k) {
            next[k] /= total;
            change = std::max(change, std::abs(next[k] - speed[k]));
        }
        speed = next;
        if (change < 1e-13) break;
    }
    return speed;
}
