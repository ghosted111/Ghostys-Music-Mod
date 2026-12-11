#include "testing.hpp"

#include "core/log.hpp"

#include <cstring>

namespace t {
std::vector<Case>& registry()
{
    static std::vector<Case> r;
    return r;
}
int& failures()
{
    static int f = 0;
    return f;
}
} // namespace t

int main(int argc, char** argv)
{
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int ran = 0;
    for (const auto& c : t::registry()) {
        if (filter && !std::strstr(c.name, filter))
            continue;
        const int before = t::failures();
        gmm::log::enable_test_capture(true);
        c.fn();
        const std::string log = gmm::log::take_test_capture();
        const bool ok = t::failures() == before;
        std::printf("[%s] %s\n", ok ? " OK " : "FAIL", c.name);
        if (!ok && !log.empty())
            std::printf("---- log ----\n%s-------------\n", log.c_str());
        ++ran;
    }
    std::printf("%d test(s), %d failed check(s)\n", ran, t::failures());
    return t::failures() == 0 ? 0 : 1;
}
