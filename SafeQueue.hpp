#pragma once
#include <condition_variable>
#include <deque>
#include <mutex>
#include <utility>

// Потокобезпечна черга "багато постачальників - багато споживачів".
template <typename T>
class SafeQueue {
public:
    SafeQueue() = default;
    SafeQueue(const SafeQueue&) = delete;
    SafeQueue& operator=(const SafeQueue&) = delete;

    // Додає елемент. Повертає false, якщо черга вже зупинена (елемент не прийнято).
    bool push(T value) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (stopped_) return false;
            queue_.push_back(std::move(value));
        }
        cv_.notify_one();
        return true;
    }

    // Блокуючо вилучає елемент. Повертає false, лише коли черга зупинена І порожня.
    bool pop(T& out) {
        std::unique_lock<std::mutex> lock(mutex_);
        // Предикат захищає від хибних пробуджень (spurious wakeups).
        cv_.wait(lock, [this] { return !queue_.empty() || stopped_; });
        if (queue_.empty()) return false;  // stopped_ == true і даних більше немає
        out = std::move(queue_.front());
        queue_.pop_front();
        return true;
    }

    // Переводить чергу у стан зупинки та будить усіх очікуючих.
    void stop() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopped_ = true;
        }
        cv_.notify_all();
    }

    bool stopped() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return stopped_;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }

    bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.empty();
    }

private:
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<T> queue_;
    bool stopped_ = false;
};
