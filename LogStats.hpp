#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

struct LogStats {
    std::uint64_t totalRequests = 0;
    std::uint64_t errors5xx = 0;
    std::uint64_t totalTimeMs = 0;
    std::uint64_t checksum = 0;  // сума (за модулем 2^64) - не залежить від порядку обробки
    std::unordered_map<std::string, std::uint64_t> ipFreq;
    std::unordered_map<std::string, std::uint64_t> urlFreq;

    // Reduce: об'єднання часткових результатів
    void merge(const LogStats& o) {
        totalRequests += o.totalRequests;
        errors5xx += o.errors5xx;
        totalTimeMs += o.totalTimeMs;
        checksum += o.checksum;
        for (const auto& [k, v] : o.ipFreq) ipFreq[k] += v;
        for (const auto& [k, v] : o.urlFreq) urlFreq[k] += v;
    }

    bool operator==(const LogStats& o) const {
        return totalRequests == o.totalRequests && errors5xx == o.errors5xx &&
               totalTimeMs == o.totalTimeMs && checksum == o.checksum &&
               ipFreq == o.ipFreq && urlFreq == o.urlFreq;
    }
};

// Map-фаза: обробка одного блоку рядків у повністю ізольованій локальній структурі.
LogStats mapBatch(const std::vector<std::string>& lines, int hashRounds);
