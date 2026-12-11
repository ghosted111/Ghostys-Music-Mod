#include "input/bindings.hpp"

#include "core/text.hpp"

namespace gmm::input {

std::optional<int> parse_key(std::string_view name_in)
{
    const std::string_view name = text::trim(name_in);
    if (name.empty())
        return std::nullopt;
    if (name.size() > 2 && name[0] == '0' && (name[1] == 'x' || name[1] == 'X')) {
        const auto v = text::parse_int(name);
        if (v && *v > 0 && *v < 256)
            return static_cast<int>(*v);
        return std::nullopt;
    }
    if (name.size() == 1) {
        const char c = name[0];
        if (c >= 'a' && c <= 'z')
            return c - 'a' + 0x41;
        if (c >= 'A' && c <= 'Z')
            return c - 'A' + 0x41;
        if (c >= '0' && c <= '9')
            return c - '0' + 0x30;
        switch (c) {
        case ']': return 0xDD;
        case '[': return 0xDB;
        case '-': return 0xBD;
        case '=': return 0xBB;
        case ',': return 0xBC;
        case '.': return 0xBE;
        case '/': return 0xBF;
        case ';': return 0xBA;
        case '\'': return 0xDE;
        case '\\': return 0xDC;
        case '`': return 0xC0;
        default: return std::nullopt;
        }
    }
    const std::string u = text::upper(name);
    if (u.size() >= 2 && u[0] == 'F') {
        const auto n = text::parse_int(u.substr(1));
        if (n && *n >= 1 && *n <= 24)
            return static_cast<int>(0x70 + *n - 1);
    }
    struct Named {
        const char* name;
        int vk;
    };
    static constexpr Named kNamed[] = {
        {"HOME", 0x24},    {"END", 0x23},       {"PGUP", 0x21},     {"PAGEUP", 0x21},  {"PRIOR", 0x21},
        {"PGDN", 0x22},    {"PAGEDOWN", 0x22},  {"NEXT", 0x22},     {"INSERT", 0x2D},  {"INS", 0x2D},
        {"DELETE", 0x2E},  {"DEL", 0x2E},       {"PAUSE", 0x13},    {"NUMPLUS", 0x6B}, {"ADD", 0x6B},
        {"NUMMINUS", 0x6D},{"SUBTRACT", 0x6D},  {"NUMMULTIPLY", 0x6A}, {"NUMDIVIDE", 0x6F},
        {"NUM0", 0x60},    {"NUM1", 0x61},      {"NUM2", 0x62},     {"NUM3", 0x63},    {"NUM4", 0x64},
        {"NUM5", 0x65},    {"NUM6", 0x66},      {"NUM7", 0x67},     {"NUM8", 0x68},    {"NUM9", 0x69},
        {"UP", 0x26},      {"DOWN", 0x28},      {"LEFT", 0x25},     {"RIGHT", 0x27},   {"SCROLLLOCK", 0x91},
    };
    for (const auto& n : kNamed)
        if (u == n.name)
            return n.vk;
    return std::nullopt;
}

std::optional<PadCombo> parse_pad_combo(std::string_view text_in)
{
    PadCombo c;
    const std::string_view t = text::trim(text_in);
    if (t.empty())
        return c;
    for (const auto& part_raw : text::split(t, '+')) {
        const std::string p = text::upper(text::trim(part_raw));
        if (p == "A") c.buttons |= pad::kA;
        else if (p == "B") c.buttons |= pad::kB;
        else if (p == "X") c.buttons |= pad::kX;
        else if (p == "Y") c.buttons |= pad::kY;
        else if (p == "LB") c.buttons |= pad::kLB;
        else if (p == "RB") c.buttons |= pad::kRB;
        else if (p == "LT") c.left_trigger = true;
        else if (p == "RT") c.right_trigger = true;
        else if (p == "UP" || p == "DPAD_UP") c.buttons |= pad::kUp;
        else if (p == "DOWN" || p == "DPAD_DOWN") c.buttons |= pad::kDown;
        else if (p == "LEFT" || p == "DPAD_LEFT") c.buttons |= pad::kLeft;
        else if (p == "RIGHT" || p == "DPAD_RIGHT") c.buttons |= pad::kRight;
        else if (p == "BACK" || p == "VIEW") c.buttons |= pad::kBack;
        else if (p == "START" || p == "MENU") c.buttons |= pad::kStart;
        else if (p == "LS" || p == "L3") c.buttons |= pad::kLS;
        else if (p == "RS" || p == "R3") c.buttons |= pad::kRS;
        else return std::nullopt;
    }
    return c;
}

} // namespace gmm::input
