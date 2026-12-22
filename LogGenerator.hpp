#pragma once
#include <cstdio>
#include <fstream>
#include <random>
#include <string>
#include <vector>

// Генерує файл логів з `count` записів. Фіксований seed -> відтворюваний результат.
inline void generateLogFile(const std::string& path, std::size_t count, unsigned seed = 42) {
    static const std::vector<std::string> ips = {
        "192.168.1.14", "10.0.0.85",  "172.16.4.12", "185.23.14.9", "10.0.0.103",
        "192.168.1.99", "203.0.113.7", "198.51.100.23", "172.16.8.31", "10.1.2.3"};
    static const std::vector<std::string> methods = {"GET", "GET", "GET", "POST", "PUT", "DELETE"};
    static const std::vector<std::string> urls = {
        "/api/v1/products", "/api/v1/login", "/api/v1/orders", "/api/v1/cart",
        "/api/v1/search?q=laptop", "/api/v1/profile", "/api/v1/payments",
        "/api/v1/recommendations", "/api/v1/orders/842"};
    static const int codes[] = {200, 200, 200, 200, 200, 200, 200, 200, 200, 200, 200, 200, 200, 200, 200,
                                201, 201, 201, 401, 403, 404, 404, 500, 502, 503};

    std::mt19937 rng(seed);
    // перші IP зустрічаються частіше - щоб топ-3 був змістовним
    std::discrete_distribution<int> ipDist({18, 14, 12, 9, 8, 7, 6, 5, 4, 3});
    std::uniform_int_distribution<int> mDist(0, methods.size() - 1);
    std::uniform_int_distribution<int> uDist(0, urls.size() - 1);
    std::uniform_int_distribution<int> cDist(0, sizeof(codes) / sizeof(codes[0]) - 1);
    std::uniform_int_distribution<int> tDist(10, 520);

    std::ofstream out(path);
    long sec = 10 * 3600 + 15 * 60;  // 10:15:00
    char buf[512];
    for (std::size_t i = 0; i < count; ++i) {
        if (i % 2 == 1) ++sec;  // ~2 записи за секунду
        int h = (sec / 3600) % 24, m = (sec / 60) % 60, s = sec % 60;
        std::snprintf(buf, sizeof buf,
                      "%s [2026-11-19T%02d:%02d:%02d] \"%s %s HTTP/1.1\" %d %dms\n",
                      ips[ipDist(rng)].c_str(), h, m, s, methods[mDist(rng)].c_str(),
                      urls[uDist(rng)].c_str(), codes[cDist(rng)], tDist(rng));
        out << buf;
    }
}
