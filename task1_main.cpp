#include <atomic>
#include <iostream>
#include <latch>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "ThreadPool.hpp"

void testExceptions() {
    std::cout << "=== Тест 1: Перевірка винятків та std::future ===\n";
    ThreadPool pool(4);

    auto f1 = pool.submit([](int a, int b) { return a * b; }, 6, 7);
    auto f2 = pool.submit([] { return std::string("Успішне обчислення"); });
    auto f3 = pool.submit([]() -> int {
        throw std::runtime_error("Помилка обчислення всередині робочого потоку!");
    });

    std::cout << "Результат f1: " << f1.get() << "\n";
    std::cout << "Результат f2: " << f2.get() << "\n";
    std::cout << "Очікуємо результат аварійної задачі...\n";
    try {
        f3.get();
        std::cout << "[FAIL] Виняток не було передано\n";
    } catch (const std::exception& e) {
        std::cout << "[OK] Виняток успішно перехоплено в main: " << e.what() << "\n";
    }

    pool.shutdown();
    try {
        pool.submit([] { return 1; });
        std::cout << "[FAIL] Задачу прийнято зупиненим пулом\n";
    } catch (const std::runtime_error& e) {
        std::cout << "[OK] Заблоковано submit після зупинки: " << e.what() << "\n";
    }
}

void testStress() {
    constexpr int kProducers = 4;
    constexpr int kTasksPerProducer = 2500;
    constexpr int kExpected = kProducers * kTasksPerProducer;

    std::cout << "\n=== Тест 2: Багатопотоковий стрес-тест (" << kExpected << " задач) ===\n";
    std::atomic<int> counter{0};
    {
        ThreadPool pool;  // кількість потоків = логічні ядра
        std::latch startLine(kProducers);  // усі генератори стартують одночасно
        std::vector<std::thread> producers;
        for (int p = 0; p < kProducers; ++p) {
            producers.emplace_back([&] {
                startLine.arrive_and_wait();
                for (int i = 0; i < kTasksPerProducer; ++i)
                    pool.submit([&counter] { counter.fetch_add(1, std::memory_order_relaxed); });
            });
        }
        for (auto& t : producers) t.join();
        pool.shutdown();  // плавна зупинка: дочекається виконання всього, що в черзі
    }

    std::cout << "Очікувано виконаних задач: " << kExpected << "\n";
    std::cout << "Фактично виконано задач:   " << counter.load() << "\n";
    if (counter.load() == kExpected)
        std::cout << "[OK] Стрес-тест пройдено без втрат і взаємних блокувань!\n";
    else
        std::cout << "[FAIL] Втрачено задач: " << kExpected - counter.load() << "\n";
}

int main() {
    testExceptions();
    testStress();
}
