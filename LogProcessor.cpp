#include <charconv>
#include "LogStats.hpp"

namespace {

constexpr std::uint64_t kFnvOffset = 14695981039346656037ULL;
constexpr std::uint64_t kFnvPrime = 1099511628211ULL;

// Імітація ресурсомісткої операції: багаторазове (ланцюгове) хешування рядка FNV-1a.
std::uint64_t heavyChecksum(std::string_view s, int rounds) {
    std::uint64_t h = kFnvOffset;
    for (int r = 0; r < rounds; ++r) {
        for (unsigned char c : s) {
            h ^= c;
            h *= kFnvPrime;
        }
        h += static_cast<std::uint64_t>(r);  // залежність між ітераціями - оптимізатор не зітре цикл
    }
    return h;
}

struct Entry {
    std::string_view ip, url;
    int status = 0;
    std::uint64_t timeMs = 0;
};

// Рядок: IP [ts] "METHOD URL PROTO" CODE TIMEms
bool parseLine(std::string_view l, Entry& e) {
    auto sp = l.find(' ');
    if (sp == std::string_view::npos) return false;
    e.ip = l.substr(0, sp);

    auto rb = l.find(']', sp);
    auto q1 = l.find('"', rb);
    if (rb == std::string_view::npos || q1 == std::string_view::npos) return false;
    auto q2 = l.find('"', q1 + 1);
    if (q2 == std::string_view::npos) return false;

    std::string_view req = l.substr(q1 + 1, q2 - q1 - 1);  // METHOD URL PROTO
    auto s1 = req.find(' ');
    if (s1 == std::string_view::npos) return false;
    auto s2 = req.find(' ', s1 + 1);
    if (s2 == std::string_view::npos) return false;
    e.url = req.substr(s1 + 1, s2 - s1 - 1);

    std::string_view rest = l.substr(q2 + 1);
    while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
    auto r1 = std::from_chars(rest.data(), rest.data() + rest.size(), e.status);
    if (r1.ec != std::errc{}) return false;
    rest.remove_prefix(r1.ptr - rest.data());
    while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
    auto r2 = std::from_chars(rest.data(), rest.data() + rest.size(), e.timeMs);
    return r2.ec == std::errc{};
}

}  // namespace

LogStats mapBatch(const std::vector<std::string>& lines, int hashRounds) {
    LogStats st;
    for (const auto& line : lines) {
        Entry e;
        if (!parseLine(line, e)) continue;  // пошкоджені рядки пропускаємо
        ++st.totalRequests;
        if (e.status >= 500 && e.status <= 599) ++st.errors5xx;
        st.totalTimeMs += e.timeMs;
        ++st.ipFreq[std::string(e.ip)];
        ++st.urlFreq[std::string(e.url)];
        st.checksum += heavyChecksum(line, hashRounds);
    }
    return st;
}
