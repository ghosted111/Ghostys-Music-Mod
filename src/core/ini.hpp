// Minimal INI reader: [section], key=value, ';' or '#' comments, quoted values.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gmm {

class Ini {
public:
    static Ini parse(std::string_view text);

    // Keys and sections are case-insensitive. A key before any section is in "".
    std::optional<std::string> get(std::string_view section, std::string_view key) const;
    bool has(std::string_view section, std::string_view key) const;

    std::string get_string(std::string_view section, std::string_view key, std::string_view fallback) const;
    bool get_bool(std::string_view section, std::string_view key, bool fallback) const;
    long long get_int(std::string_view section, std::string_view key, long long fallback,
                      long long min_v, long long max_v) const;
    double get_double(std::string_view section, std::string_view key, double fallback,
                      double min_v, double max_v) const;

    // Lines that could not be parsed, for the log ("line 12: ...").
    const std::vector<std::string>& warnings() const noexcept { return warnings_; }

private:
    std::map<std::string, std::map<std::string, std::string>> data_;
    std::vector<std::string> warnings_;
};

} // namespace gmm
