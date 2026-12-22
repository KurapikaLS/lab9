#pragma once
#include <functional>
#include <future>
#include <memory>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

#include "SafeQueue.hpp"

class ThreadPool {
public:
    // За замовчуванням - за кількістю логічних ядер процесора.
    explicit ThreadPool(std::size_t threads = std::thread::hardware_concurrency()) {
        if (threads == 0) threads = 1;  // hardware_concurrency() може повернути 0
        workers_.reserve(threads);
        for (std::size_t i = 0; i < threads; ++i)
            workers_.emplace_back([this] { workerLoop(); });
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    ~ThreadPool() { shutdown(); }

    // Приймає будь-який викликаний об'єкт з довільними аргументами, повертає std::future.
    template <typename F, typename... Args>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>> {
        using R = std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>;

        // packaged_task рухомий, але не копійований, а std::function вимагає копійованості,
        // тому загортаємо задачу у shared_ptr.
        auto task = std::make_shared<std::packaged_task<R()>>(
            [fn = std::forward<F>(f),
             ... captured = std::forward<Args>(args)]() mutable -> R {
                return std::invoke(std::move(fn), std::move(captured)...);
            });
        std::future<R> result = task->get_future();

        if (!tasks_.push([task] { (*task)(); }))
            throw std::runtime_error("Спроба додати задачу в зупинений ThreadPool");
        return result;
    }

    // М'яка зупинка: нові задачі не приймаються, але вже додані - виконуються.
    void shutdown() {
        tasks_.stop();
        for (auto& t : workers_)
            if (t.joinable() && t.get_id() != std::this_thread::get_id()) t.join();
    }

    std::size_t size() const { return workers_.size(); }

private:
    void workerLoop() {
        std::function<void()> job;
        // pop() повертає false лише коли чергу зупинено і вона порожня
        while (tasks_.pop(job)) job();
    }

    SafeQueue<std::function<void()>> tasks_;
    std::vector<std::thread> workers_;
};
