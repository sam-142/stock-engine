#include "engine_files.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace {

const std::string SALES_HEADER = "launch,design,colour,kind,size,minute";
const std::string SIZES_HEADER = "launch,design,colour,kind,size,sold_out_minute";

int size_index(const std::string& name) {
    const auto found = std::find(SIZE_NAMES.begin(), SIZE_NAMES.end(), name);
    if (found == SIZE_NAMES.end()) throw std::runtime_error("unknown size " + name);
    return static_cast<int>(found - SIZE_NAMES.begin());
}

double to_minute(const std::string& text) {
    std::size_t used = 0;
    const double minute = std::stod(text, &used);
    if (used != text.size() || !(minute >= 0)) throw std::runtime_error("bad minute " + text);
    return minute;
}

// Calls use(key, size, last field) for each row.
template <class Use>
void read_rows(const std::filesystem::path& path, const std::string& header, Use use) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("cannot open " + path.string());
    std::string line;
    if (!std::getline(file, line) || line != header)
        throw std::runtime_error(path.string() + ": unexpected header");
    for (int number = 2; std::getline(file, line); ++number) {
        std::vector<std::string> fields(1);
        for (char c : line) {
            if (c == ',') fields.emplace_back();
            else fields.back() += c;
        }
        try {
            if (fields.size() != 6) throw std::runtime_error("expected 6 fields");
            use(DesignKey{fields[0], fields[1], fields[2], fields[3]}, size_index(fields[4]), fields[5]);
        } catch (const std::exception& error) {
            throw std::runtime_error(path.string() + " line " + std::to_string(number) + ": " + error.what());
        }
    }
}

}  // namespace

Designs read_designs(const std::filesystem::path& folder) {
    Designs designs;
    read_rows(folder / "sizes.csv", SIZES_HEADER, [&](const DesignKey& key, int size, const std::string& last) {
        auto [entry, added] = designs.try_emplace(key);
        if (added) entry->second.sold_out.fill(NOT_STOCKED);
        entry->second.sold_out[size] = last.empty() ? NEVER : to_minute(last);
    });
    read_rows(folder / "sales.csv", SALES_HEADER, [&](const DesignKey& key, int size, const std::string& last) {
        const auto entry = designs.find(key);
        if (entry == designs.end()) throw std::runtime_error("design is not in sizes.csv");
        entry->second.sales.push_back({to_minute(last), size});
    });
    return designs;
}

void write_designs(const std::filesystem::path& folder, const Designs& designs) {
    std::filesystem::create_directories(folder);
    std::ofstream sales(folder / "sales.csv"), sizes(folder / "sizes.csv");
    const int digits = std::numeric_limits<double>::max_digits10;   // reads back as the same number
    sales << std::setprecision(digits) << SALES_HEADER << '\n';
    sizes << std::setprecision(digits) << SIZES_HEADER << '\n';
    for (const auto& [key, launch] : designs) {
        const std::string start = key.launch + ',' + key.design + ',' + key.colour + ',' + key.kind + ',';
        for (const Sale& sale : launch.sales)
            sales << start << SIZE_NAMES[sale.size] << ',' << sale.minute << '\n';
        for (int k = 0; k < K; ++k) {
            if (launch.sold_out[k] == NOT_STOCKED) continue;
            sizes << start << SIZE_NAMES[k] << ',';
            if (launch.sold_out[k] != NEVER) sizes << launch.sold_out[k];
            sizes << '\n';
        }
    }
    if (!sales.flush() || !sizes.flush()) throw std::runtime_error("cannot write to " + folder.string());
}
