#include "engine_files.hpp"
#include "simulator.hpp"
#include "size_speeds.hpp"

#include <cstdio>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

namespace {

constexpr const char* USAGE =
    "stock_engine speeds FOLDER [--launch NAME] [--kind KIND]\n"
    "    Print each size's share of sales and its share by speed while in stock.\n"
    "stock_engine simulate FOLDER [--designs N] [--customers N] [--seed N]\n"
    "    Write invented launches, with too many XS and too few M, to FOLDER.\n";

using Options = std::map<std::string, std::string>;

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
    const auto number = [&](const char* name, int otherwise) {
        return options.contains(name) ? std::stoi(options.at(name)) : otherwise;
    };
    const int customers = number("--customers", 60);
    if (customers < 0) throw std::runtime_error("--customers cannot be negative");
    std::mt19937 rng(number("--seed", 1));
    Designs designs;
    for (int i = 1; i <= number("--designs", 3); ++i)
        designs[{"simulated", "Design " + std::to_string(i), "", "tee"}] =
            simulate_launch(rng, customers, {0.15, 0.25, 0.30, 0.20, 0.10}, {14, 10, 8, 8, 4}).launch;
    write_designs(folder, designs);
}

}  // namespace

int main(int argc, char** argv) {
    const std::string command = argc > 1 ? argv[1] : "";
    if ((command != "speeds" && command != "simulate") || argc % 2 == 0) {
        std::cerr << USAGE;
        return 2;
    }
    try {
        Options options;
        for (int i = 3; i < argc; i += 2) {
            const std::string name = argv[i];
            const bool known = command == "speeds"
                ? name == "--launch" || name == "--kind"
                : name == "--designs" || name == "--customers" || name == "--seed";
            if (!known) throw std::runtime_error("unknown option " + name);
            options[name] = argv[i + 1];
        }
        command == "speeds" ? speeds(argv[2], options) : simulate(argv[2], options);
    } catch (const std::exception& error) {
        std::cerr << "stock_engine: " << error.what() << '\n';
        return 1;
    }
}
