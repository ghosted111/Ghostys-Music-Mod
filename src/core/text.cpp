#include "core/text.hpp"

#include <cctype>
#include <charconv>
#include <cstdio>
#include <cstdlib>

namespace gmm::text {

std::string_view trim(std::string_view s) noexcept
{
    std::size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n' || s[b] == '\f' || s[b] == '\v'))
        ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n' || s[e - 1] == '\f' || s[e - 1] == '\v'))
        --e;
    // UTF-8 BOM at the very start of a file.
    if (e - b >= 3 && static_cast<unsigned char>(s[b]) == 0xEF && static_cast<unsigned char>(s[b + 1]) == 0xBB &&
        static_cast<unsigned char>(s[b + 2]) == 0xBF)
        return trim(s.substr(b + 3, e - b - 3));
    return s.substr(b, e - b);
}

std::string lower(std::string_view s)
{
    std::string out(s);
    for (char& c : out)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string upper(std::string_view s)
{
    std::string out(s);
    for (char& c : out)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

bool iequals(std::string_view a, std::string_view b) noexcept
{
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

bool starts_with_i(std::string_view s, std::string_view prefix) noexcept
{
    return s.size() >= prefix.size() && iequals(s.substr(0, prefix.size()), prefix);
}

std::vector<std::string> split(std::string_view s, char sep)
{
    std::vector<std::string> out;
    std::size_t start = 0;
    for (std::size_t i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == sep) {
            out.emplace_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
    return out;
}

std::optional<bool> parse_bool(std::string_view s) noexcept
{
    s = trim(s);
    if (s == "1" || iequals(s, "true") || iequals(s, "yes") || iequals(s, "on"))
        return true;
    if (s == "0" || iequals(s, "false") || iequals(s, "no") || iequals(s, "off"))
        return false;
    return std::nullopt;
}

std::optional<long long> parse_int(std::string_view s) noexcept
{
    s = trim(s);
    if (s.empty())
        return std::nullopt;
    bool neg = false;
    if (s.front() == '-' || s.front() == '+') {
        neg = s.front() == '-';
        s.remove_prefix(1);
    }
    int base = 10;
    if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        base = 16;
        s.remove_prefix(2);
    }
    unsigned long long v = 0;
    const auto r = std::from_chars(s.data(), s.data() + s.size(), v, base);
    if (r.ec != std::errc{} || r.ptr != s.data() + s.size())
        return std::nullopt;
    const long long sv = static_cast<long long>(v);
    return neg ? -sv : sv;
}

std::optional<double> parse_double(std::string_view s) noexcept
{
    const std::string tmp(trim(s));
    if (tmp.empty())
        return std::nullopt;
    char* end = nullptr;
    const double v = std::strtod(tmp.c_str(), &end);
    if (end != tmp.c_str() + tmp.size())
        return std::nullopt;
    return v;
}

std::uint32_t joaat(std::string_view s) noexcept
{
    std::uint32_t h = 0;
    for (char ch : s) {
        h += static_cast<std::uint8_t>(std::tolower(static_cast<unsigned char>(ch)));
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

std::string sanitize_display(std::string_view s, std::size_t max_bytes)
{
    std::string out;
    out.reserve(s.size() < max_bytes ? s.size() : max_bytes);
    for (char c : s) {
        const auto u = static_cast<unsigned char>(c);
        if (u < 0x20 || u == 0x7F)
            continue;
        out.push_back(c);
    }
    if (out.size() > max_bytes) {
        out.resize(max_bytes);
        // Do not leave half a UTF-8 sequence at the end.
        while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80)
            out.pop_back();
        if (!out.empty() && (static_cast<unsigned char>(out.back()) & 0x80))
            out.pop_back();
    }
    return out;
}

std::string format_hex32(std::uint32_t v)
{
    char buf[16];
    std::snprintf(buf, sizeof(buf), "0x%08X", v);
    return buf;
}

} // namespace gmm::text
