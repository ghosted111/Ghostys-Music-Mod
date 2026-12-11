// Small string helpers shared by the config, playlist and handshake parsers.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gmm::text {

std::string_view trim(std::string_view s) noexcept;
std::string lower(std::string_view s);
std::string upper(std::string_view s);
bool iequals(std::string_view a, std::string_view b) noexcept;
bool starts_with_i(std::string_view s, std::string_view prefix) noexcept;
std::vector<std::string> split(std::string_view s, char sep);

std::optional<bool> parse_bool(std::string_view s) noexcept;
std::optional<long long> parse_int(std::string_view s) noexcept;      // decimal or 0x hex
std::optional<double> parse_double(std::string_view s) noexcept;

// RAGE JOAAT (Jenkins one-at-a-time) over the lowercase ASCII text.
std::uint32_t joaat(std::string_view s) noexcept;

// Strips characters that must not reach game text or a command line.
std::string sanitize_display(std::string_view s, std::size_t max_bytes);

std::string format_hex32(std::uint32_t v);

} // namespace gmm::text
