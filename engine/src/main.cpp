#include "engine_files.hpp"
#include "forecast.hpp"
#include "simulator.hpp"
#include "size_speeds.hpp"

#include <cstdio>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>

namespace {

constexpr const char* USAGE =
    "stock_engine speeds FOLDER [--launch NAME] [--kind KIND]\n"
    "    Print each size's share of sales and its share by speed while in stock.\n"
    "stock_engine forecast FOLDER --kind KIND [--before LAUNCH] [--seed N]\n"
    "    Forecast demand for one new design, from every launch or only those before LAUNCH.\n"
    "stock_engine backtest FOLDER --kind KIND [--using launches|results] [--seed N]\n"
    "    Forecast each past result from earlier launches, or from every result listed above it.\n"
    "stock_engine simulate FOLDER [--designs N] [--customers N] [--seed N]\n"
    "    Write invented launches, with too many XS and too few M, to FOLDER.\n";

using Options = std::map<std::string, std::string>;

const std::map<std::string, std::set<std::string>> COMMANDS = {
    {"speeds", {"--launch", "--kind"}},
    {"forecast", {"--kind", "--before", "--seed"}},
    {"backtest", {"--kind", "--using", "--seed"}},
    {"simulate", {"--designs", "--customers", "--seed"}},
};

constexpr int GUESSES = 200000, FUTURES = 100000;

int number(const Options& options, const std::string& name, int otherwise) {
    return options.contains(name) ? std::stoi(options.at(name)) : otherwise;
}

// One design at one launch. Its colours are measured separately for size speeds, because
// they run out separately, but forecast together.
struct Outcome {
    std::string launch, design;
    Result result;
    std::vector<Launch> colours;
};

// In launch order, because launches are named by date.
std::vector<Outcome> outcomes(const std::string& folder, const Options& options) {
    if (!options.contains("--kind")) throw std::runtime_error("--kind is needed, such as --kind tee");
    std::vector<Outcome> found;
    for (const auto& [key, launch] : read_designs(folder)) {
        if (key.kind != options.at("--kind")) continue;
        if (found.empty() || found.back().launch != key.launch || found.back().design != key.design)
            found.push_back({key.launch, key.design, {0, false}, {}});
        Outcome& outcome = found.back();
        outcome.result.units += static_cast<int>(launch.sales.size());
        for (double minute : launch.sold_out)
            if (minute != NEVER && minute != NOT_STOCKED) outcome.result.sold_out = true;
        outcome.colours.push_back(launch);
    }
    return found;
}

Futures forecast_from(const std::vector<Outcome>& past, unsigned seed) {
    std::vector<Result> results;
    std::vector<Launch> launches;
    for (const Outcome& outcome : past) {
        results.push_back(outcome.result);
        launches.insert(launches.end(), outcome.colours.begin(), outcome.colours.end());
    }
    return imagine(learn(results, GUESSES, seed), size_speeds(launches), FUTURES, seed + 1);
}

void forecast(const std::string& folder, const Options& options) {
    auto past = outcomes(folder, options);
    if (options.contains("--before"))
        std::erase_if(past, [&](const Outcome& o) { return o.launch >= options.at("--before"); });
    if (past.empty()) throw std::runtime_error("no past results match");

    const Futures futures = forecast_from(past, number(options, "--seed", 1));
    std::puts("size,low,middle,high");
    const auto print = [](const char* name, Range r) { std::printf("%s,%d,%d,%d\n", name, r.low, r.middle, r.high); };
    for (int k = 0; k < K; ++k) print(SIZE_NAMES[k].data(), size_range(futures, k));
    print("total", total_range(futures));
}

void backtest(const std::string& folder, const Options& options) {
    const std::string use = options.contains("--using") ? options.at("--using") : "launches";
    if (use != "launches" && use != "results") throw std::runtime_error("--using must be launches or results");
    const auto all = outcomes(folder, options);
    std::puts("launch,design,low,middle,high,sold,sold_out");
    for (std::size_t i = 1; i < all.size(); ++i) {
        std::vector<Outcome> past(all.begin(), all.begin() + i);
        if (use == "launches")
            std::erase_if(past, [&](const Outcome& o) { return o.launch == all[i].launch; });
        if (past.empty()) continue;
        const Range r = total_range(forecast_from(past, number(options, "--seed", 1)));
        std::printf("%s,%s,%d,%d,%d,%d,%s\n", all[i].launch.c_str(), all[i].design.c_str(), r.low, r.middle,
                    r.high, all[i].result.units, all[i].result.sold_out ? "yes" : "no");
    }
}

void speeds(const std::string& folder, const Options& options) {
    std::vector<Launch> chosen;
    for (const auto& [key, launch] : read_designs(folder)) {
        if (options.contains("--launch") && options.at("--launch") != key.launch) continue;
        if (options.contains("--kind") && options.at("--kind") != key.kind) continue;
        chosen.push_back(launch);
    }
    std::array<int, K> sold{};
    int total = 0;
    for (const Launch& launch : chosen)
        for (const Sale& sale : launch.sales) ++sold[sale.size], ++total;
    if (total == 0) throw std::runtime_error("no sales match");

    const auto speed = size_speeds(chosen);
    std::puts("size,sold,share_of_sales,share_by_speed");
    for (int k = 0; k < K; ++k)
        std::printf("%s,%d,%.12f,%.12f\n", SIZE_NAMES[k].data(), sold[k], double(sold[k]) / total, speed[k]);
}

void simulate(const std::string& folder, const Options& options) {
    const int customers = number(options, "--customers", 60);
    if (customers < 0) throw std::runtime_error("--customers cannot be negative");
    std::mt19937 rng(number(options, "--seed", 1));
    Designs designs;
    for (int i = 1; i <= number(options, "--designs", 3); ++i)
        designs[{"simulated", "Design " + std::to_string(i), "", "tee"}] =
            simulate_launch(rng, customers, {0.15, 0.25, 0.30, 0.20, 0.10}, {14, 10, 8, 8, 4}).launch;
    write_designs(folder, designs);
}

}  // namespace

int main(int argc, char** argv) {
    const std::string command = argc > 1 ? argv[1] : "";
    if (!COMMANDS.contains(command) || argc % 2 == 0) {
        std::cerr << USAGE;
        return 2;
    }
    try {
        Options options;
        for (int i = 3; i < argc; i += 2) {
            const std::string name = argv[i];
            if (!COMMANDS.at(command).contains(name)) throw std::runtime_error("unknown option " + name);
            options[name] = argv[i + 1];
        }
        if (command == "speeds") speeds(argv[2], options);
        if (command == "forecast") forecast(argv[2], options);
        if (command == "backtest") backtest(argv[2], options);
        if (command == "simulate") simulate(argv[2], options);
    } catch (const std::exception& error) {
        std::cerr << "stock_engine: " << error.what() << '\n';
        return 1;
    }
}
