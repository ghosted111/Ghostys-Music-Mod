#include "core/ini.hpp"

#include "core/text.hpp"

#include <algorithm>

namespace gmm {

Ini Ini::parse(std::string_view text)
{
    Ini ini;
    std::string section;
    std::size_t line_no = 0;
    std::size_t pos = 0;
    while (pos <= text.size()) {
        const std::size_t nl = text.find('\n', pos);
        const std::string_view raw = text.substr(pos, nl == std::string_view::npos ? std::string_view::npos : nl - pos);
        pos = (nl == std::string_view::npos) ? text.size() + 1 : nl + 1;
        ++line_no;

        const std::string_view line = text::trim(raw);
        if (line.empty() || line.front() == ';' || line.front() == '#')
            continue;
        if (line.front() == '[') {
            const auto close = line.find(']');
            if (close == std::string_view::npos) {
                ini.warnings_.push_back("line " + std::to_string(line_no) + ": section without ']'");
                continue;
            }
            section = text::lower(text::trim(line.substr(1, close - 1)));
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string_view::npos) {
            ini.warnings_.push_back("line " + std::to_string(line_no) + ": expected key=value");
            continue;
        }
        const std::string key = text::lower(text::trim(line.substr(0, eq)));
        std::string_view value = text::trim(line.substr(eq + 1));
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
            value = value.substr(1, value.size() - 2);
        } else {
            // Inline comment after whitespace: "key = 5   ; note"
            for (std::size_t i = 1; i < value.size(); ++i) {
                if ((value[i] == ';' || value[i] == '#') && (value[i - 1] == ' ' || value[i - 1] == '\t')) {
                    value = text::trim(value.substr(0, i));
                    break;
                }
            }
        }
        if (key.empty()) {
            ini.warnings_.push_back("line " + std::to_string(line_no) + ": empty key");
            continue;
        }
        ini.data_[section][key] = std::string(value);
    }
    return ini;
}

std::optional<std::string> Ini::get(std::string_view section, std::string_view key) const
{
    const auto s = data_.find(text::lower(section));
    if (s == data_.end())
        return std::nullopt;
    const auto k = s->second.find(text::lower(key));
    if (k == s->second.end())
        return std::nullopt;
    return k->second;
}

bool Ini::has(std::string_view section, std::string_view key) const
{
    return get(section, key).has_value();
}

std::string Ini::get_string(std::string_view section, std::string_view key, std::string_view fallback) const
{
    auto v = get(section, key);
    return v ? *v : std::string(fallback);
}

bool Ini::get_bool(std::string_view section, std::string_view key, bool fallback) const
{
    const auto v = get(section, key);
    if (!v)
        return fallback;
    const auto b = text::parse_bool(*v);
    return b ? *b : fallback;
}

long long Ini::get_int(std::string_view section, std::string_view key, long long fallback, long long min_v,
                       long long max_v) const
{
    const auto v = get(section, key);
    if (!v)
        return fallback;
    const auto n = text::parse_int(*v);
    if (!n)
        return fallback;
    return std::clamp(*n, min_v, max_v);
}

double Ini::get_double(std::string_view section, std::string_view key, double fallback, double min_v,
                       double max_v) const
{
    const auto v = get(section, key);
    if (!v)
        return fallback;
    const auto n = text::parse_double(*v);
    if (!n)
        return fallback;
    return std::clamp(*n, min_v, max_v);
}

} // namespace gmm
