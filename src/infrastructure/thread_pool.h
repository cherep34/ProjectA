#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <vector>

// Это реализация шаблона "Monitor Object" (из каталога GoF/GRASP):
// очередь задач и мьютекс инкапсулированы внутри, внешние клиенты
// взаимодействуют только через синхронизированный метод submit().
// Задача: обеспечить безопасный доступ к общей очереди задач из множества потоков.
// Плата: накладные расходы на блокировку мьютекса при каждом вызове submit() 
// и пробуждение потоков через condition_variable.
class ThreadPool {
private:
    std::vector<std::jthread> workers_;
    std::queue<std::function<void()>> tasks_;
    mutable std::mutex queue_mutex_;
    std::condition_variable cv_;
    bool shutdown_requested_{false};

public:
    explicit ThreadPool(std::size_t num_threads = std::thread::hardware_concurrency()) {
        if (num_threads == 0) num_threads = 1;
        workers_.reserve(num_threads);
        for (std::size_t i = 0; i < num_threads; ++i) {
            workers_.emplace_back([this](std::stop_token st) {
                worker_loop(st);
            });
        }
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
    ThreadPool(ThreadPool&&) = delete;
    ThreadPool& operator=(ThreadPool&&) = delete;

    ~ThreadPool() {
        shutdown();
    }

    template <class F>
    void submit(F&& task) {
        {
            std::lock_guard lock(queue_mutex_);
            if (shutdown_requested_) {
                throw std::runtime_error("ThreadPool: cannot submit tasks after shutdown");
            }
            tasks_.push(std::forward<F>(task));
        }
        cv_.notify_one();
    }

    void shutdown() {
        {
            std::unique_lock lock(queue_mutex_);
            if (shutdown_requested_) return;
            shutdown_requested_ = true;
            
            // Ждём, пока все задачи не будут выполнены
            cv_.wait(lock, [this] { return tasks_.empty(); });
        }
        cv_.notify_all();
    }

    std::size_t size() const noexcept {
        return workers_.size();
    }

private:
    void worker_loop(std::stop_token st) {
        while (true) {
            std::function<void()> task;
            {
                std::unique_lock lock(queue_mutex_);
                cv_.wait(lock, [&] {
                    return !tasks_.empty() || shutdown_requested_ || st.stop_requested();
                });
                
                if (!tasks_.empty()) {
                    task = std::move(tasks_.front());
                    tasks_.pop();
                    cv_.notify_all(); 
                } else {
                    return;
                }
            }
            task();
        }
    }
};