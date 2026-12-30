#pragma once

#include "launch.hpp"

#include <filesystem>
#include <map>
#include <string>

struct DesignKey {
    std::string launch, design, colour, kind;
    auto operator<=>(const DesignKey&) const = default;
};

using Designs = std::map<DesignKey, Launch>;

// Read or write sales.csv and sizes.csv, the files shared with the Python pipeline.
// A blank sold-out minute means the size never ran out. A size with no row was not stocked.
Designs read_designs(const std::filesystem::path& folder);
void write_designs(const std::filesystem::path& folder, const Designs& designs);
