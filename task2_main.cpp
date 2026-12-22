#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <future>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "LogGenerator.hpp"
#include "LogStats.hpp"
#include "ThreadPool.hpp"

using Clock = std::chrono::steady_clock;
constexpr std::size_t kBatchSize = 5000;

// setw рахує байти, а кирилиця в UTF-8 - 2 байти/символ, тому доповнюємо пробілами вручну
static std::string pad(const std::string& s, std::size_t width) {
    std::size_t chars = 0;
    for (unsigned char c : s) if ((c & 0xC0) != 0x80) ++chars;
    return s + std::string(width > chars ? width - chars : 0, ' ');
}

static double msSince(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

// Еталон: однопотокова обробка (читання + Map усього файлу без розбиття на потоки)
LogStats runSingle(const std::string& path, int rounds) {
    std::ifstream in(path);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) lines.push_back(std::move(line));
    return mapBatch(lines, rounds);
}

// MapReduce: головний потік читає порціями по 5000 рядків -> кожен батч у пул (Map),
// після читання збирає future і зливає результати (Reduce).
LogStats runPool(const std::string& path, int rounds, std::size_t threads) {
    ThreadPool pool(threads);
    std::vector<std::future<LogStats>> futures;
    std::ifstream in(path);
    std::vector<std::string> batch;
    batch.reserve(kBatchSize);
    std::string line;

    auto flush = [&] {
        if (batch.empty()) return;
        futures.push_back(pool.submit(
            [rounds](std::vector<std::string> b) { return mapBatch(b, rounds); },
            std::move(batch)));
        batch = {};
        batch.reserve(kBatchSize);
    };
    while (std::getline(in, line)) {
        batch.push_back(std::move(line));
        if (batch.size() == kBatchSize) flush();
    }
    flush();

    LogStats total;  // Reduce
    for (auto& f : futures) total.merge(f.get());
    return total;
}

static void printAnalytics(const LogStats& s) {
    std::cout << "\n=== Зведена аналітика за логами ===\n";
    std::cout << "Загальна кількість запитів: " << s.totalRequests << "\n";
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Відсоток помилок 5xx:       "
              << 100.0 * s.errors5xx / s.totalRequests << "% (" << s.errors5xx << ")\n";
    std::cout << "Середній час відповіді:     "
              << double(s.totalTimeMs) / s.totalRequests << " мс\n";
    std::cout << "Контрольна сума:            " << s.checksum << "\n";

    std::vector<std::pair<std::string, std::uint64_t>> v(s.ipFreq.begin(), s.ipFreq.end());
    std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) {
        return a.second != b.second ? a.second > b.second : a.first < b.first;
    });
    std::cout << "Топ-3 найактивніші IP:\n";
    for (std::size_t i = 0; i < std::min<std::size_t>(3, v.size()); ++i)
        std::cout << "  " << i + 1 << ". " << std::left << std::setw(16) << v[i].first
                  << std::right << v[i].second << " запитів\n";
}

int main(int argc, char** argv) {
    const std::size_t records = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 500000;
    const int rounds = argc > 2 ? std::atoi(argv[2]) : 100;  // складність Map-фази
    const std::string path = "access.log";

    std::cout << "Генерація файлу " << path << " (" << records << " записів)...\n";
    generateLogFile(path, records);

    // прогрівання кешу файлової системи, щоб перший замір не був несправедливо повільним
    { std::ifstream warm(path); std::string l; while (std::getline(warm, l)) {} }

    auto t0 = Clock::now();
    LogStats ref = runSingle(path, rounds);
    double tSingle = msSince(t0);

    printAnalytics(ref);

    std::cout << "\n=== Порівняльний бенчмарк (Single-Thread vs MapReduce ThreadPool) ===\n";
    std::cout << pad("Конфігурація", 18) << pad("Час (мс)", 12) << pad("Прискорення (S)", 17)
              << "Валідація\n";
    std::cout << std::string(58, '-') << "\n";
    std::cout << std::fixed << std::setprecision(2);
    {
        std::ostringstream t; t << std::fixed << std::setprecision(2) << tSingle;
        std::cout << pad("1 потік (Single)", 18) << pad(t.str(), 12) << pad("1.00x", 17)
                  << "OK (Еталон)\n";
    }

    bool allOk = true;
    for (std::size_t n : {2, 4, 12}) {
        t0 = Clock::now();
        LogStats res = runPool(path, rounds, n);
        double t = msSince(t0);
        bool ok = (res == ref);
        allOk = allOk && ok;
        std::string name = "Pool (" + std::to_string(n) + " пот.)";
        std::ostringstream ts, sp;
        ts << std::fixed << std::setprecision(2) << t;
        sp << std::fixed << std::setprecision(2) << tSingle / t << "x";
        std::cout << pad(name, 18) << pad(ts.str(), 12) << pad(sp.str(), 17)
                  << (ok ? "OK" : "MISMATCH!") << "\n";
    }
    std::cout << (allOk ? "\n[OK] Усі результати ідентичні еталонному.\n"
                        : "\n[FAIL] Виявлено розбіжність результатів!\n");
    return allOk ? 0 : 1;
}
