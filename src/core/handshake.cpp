#include "core/handshake.hpp"

#include "core/text.hpp"

namespace gmm {

namespace {

struct Cursor {
    std::string_view s;
    std::size_t i = 0;
    void ws()
    {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n'))
            ++i;
    }
    bool eat(char c)
    {
        ws();
        if (i < s.size() && s[i] == c) {
            ++i;
            return true;
        }
        return false;
    }
};

bool read_string(Cursor& c, std::string& out)
{
    c.ws();
    if (c.i >= c.s.size() || c.s[c.i] != '"')
        return false;
    ++c.i;
    out.clear();
    while (c.i < c.s.size()) {
        const char ch = c.s[c.i++];
        if (ch == '"')
            return true;
        if (ch == '\\') {
            if (c.i >= c.s.size())
                return false;
            const char e = c.s[c.i++];
            switch (e) {
            case 'n': out.push_back('\n'); break;
            case 't': out.push_back('\t'); break;
            case 'r': out.push_back('\r'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'u': {
                if (c.i + 4 > c.s.size())
                    return false;
                const auto cp = text::parse_int("0x" + std::string(c.s.substr(c.i, 4)));
                c.i += 4;
                if (!cp)
                    return false;
                const auto v = static_cast<unsigned>(*cp);
                if (v < 0x80) {
                    out.push_back(static_cast<char>(v));
                } else if (v < 0x800) {
                    out.push_back(static_cast<char>(0xC0 | (v >> 6)));
                    out.push_back(static_cast<char>(0x80 | (v & 0x3F)));
                } else {
                    out.push_back(static_cast<char>(0xE0 | (v >> 12)));
                    out.push_back(static_cast<char>(0x80 | ((v >> 6) & 0x3F)));
                    out.push_back(static_cast<char>(0x80 | (v & 0x3F)));
                }
                break;
            }
            default: out.push_back(e); break;
            }
        } else {
            out.push_back(ch);
        }
    }
    return false;
}

bool skip_value(Cursor& c, int depth = 0)
{
    if (depth > 32)
        return false;
    c.ws();
    if (c.i >= c.s.size())
        return false;
    const char ch = c.s[c.i];
    if (ch == '"') {
        std::string tmp;
        return read_string(c, tmp);
    }
    if (ch == '{' || ch == '[') {
        const char close = ch == '{' ? '}' : ']';
        ++c.i;
        if (c.eat(close))
            return true;
        while (true) {
            if (ch == '{') {
                std::string k;
                if (!read_string(c, k) || !c.eat(':'))
                    return false;
            }
            if (!skip_value(c, depth + 1))
                return false;
            if (c.eat(','))
                continue;
            return c.eat(close);
        }
    }
    while (c.i < c.s.size() && c.s[c.i] != ',' && c.s[c.i] != '}' && c.s[c.i] != ']')
        ++c.i;
    return true;
}

} // namespace

std::optional<std::map<std::string, std::string>> parse_flat_json_object(std::string_view json)
{
    Cursor c{json, 0};
    if (!c.eat('{'))
        return std::nullopt;
    std::map<std::string, std::string> out;
    if (c.eat('}'))
        return out;
    while (true) {
        std::string key;
        if (!read_string(c, key) || !c.eat(':'))
            return std::nullopt;
        c.ws();
        if (c.i < c.s.size() && c.s[c.i] == '"') {
            std::string v;
            if (!read_string(c, v))
                return std::nullopt;
            out[key] = v;
        } else if (c.i < c.s.size() && (c.s[c.i] == '{' || c.s[c.i] == '[')) {
            if (!skip_value(c))
                return std::nullopt;
        } else {
            const std::size_t start = c.i;
            if (!skip_value(c))
                return std::nullopt;
            out[key] = std::string(text::trim(c.s.substr(start, c.i - start)));
        }
        if (c.eat(','))
            continue;
        if (c.eat('}'))
            return out;
        return std::nullopt;
    }
}

StationHandshake parse_station_handshake(std::string_view json)
{
    StationHandshake h;
    const auto obj = parse_flat_json_object(json);
    if (!obj) {
        h.state = StationHandshake::State::Missing;
        h.reason = "unreadable handshake file";
        return h;
    }
    auto get = [&](const char* k) -> std::string {
        const auto it = obj->find(k);
        return it == obj->end() ? std::string() : it->second;
    };
    const std::string state = text::lower(get("state"));
    h.label = text::sanitize_display(get("label"), 255);
    h.reason = text::sanitize_display(get("reason"), 255);
    h.nonce = get("nonce");
    if (const auto v = text::parse_int(get("station_hash")); v && *v > 0 && *v <= 0xFFFFFFFFLL)
        h.station_hash = static_cast<std::uint32_t>(*v);
    if (const auto v = text::parse_int(get("station_index")); v && *v >= 0 && *v < 256)
        h.station_index = static_cast<std::int32_t>(*v);

    if (state == "ready" && (h.station_hash != 0 || h.station_index >= 0))
        h.state = StationHandshake::State::Ready;
    else if (state == "failed")
        h.state = StationHandshake::State::Failed;
    else if (state == "pending" || state == "ready")
        h.state = StationHandshake::State::Pending;
    else
        h.state = StationHandshake::State::Missing;
    return h;
}

const char* to_string(StationHandshake::State s) noexcept
{
    switch (s) {
    case StationHandshake::State::Missing: return "missing";
    case StationHandshake::State::Pending: return "pending";
    case StationHandshake::State::Ready: return "ready";
    case StationHandshake::State::Failed: return "failed";
    }
    return "?";
}

} // namespace gmm
