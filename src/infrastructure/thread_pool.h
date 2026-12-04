#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <vector>
#include "lock_free_stack.h" // <-- Подключаем наш lock-free стек

class ThreadPool {
private:
    std::vector<std::jthread> workers_;
    
    // ЗАМЕНА: вместо std::queue + std::mutex для данных, используем LockFreeStack
    LockFreeStack<std::function<void()>> tasks_;
    
    // Мьютекс и CV оставляем ТОЛЬКО для управления сном/пробуждением потоков
    mutable std::mutex wake_mutex_;
    std::condition_variable cv_;
    std::atomic<bool> shutdown_requested_{false};
    
    std::size_t active_tasks_{0};
    std::condition_variable done_cv_;
    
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
        // 1. Кладем задачу в lock-free структуру (без мьютекса!)
        tasks_.push(std::forward<F>(task));
        // 2. Будим один спящий поток, чтобы он забрал задачу
        cv_.notify_one();
    }
    
    void shutdown() {
        shutdown_requested_.store(true, std::memory_order_release);
        // Будим ВСЕ потоки, чтобы они проверили флаг shutdown и вышли
        cv_.notify_all(); 
        
        std::unique_lock lock(wake_mutex_);
        // Ждем, пока стек опустеет И все взятые задачи завершатся
        done_cv_.wait(lock, [this] {
            return tasks_.empty() && active_tasks_ == 0;
        });
    }
    
    std::size_t size() const noexcept {
        return workers_.size();
    }
    
private:
    void worker_loop(std::stop_token st) {
        while (true) {
            // Пытаемся взять задачу из lock-free стека
            auto task_opt = tasks_.pop();
            
            if (task_opt.has_value()) {
                // Успешно взяли задачу
                auto task = std::move(task_opt.value());
                ++active_tasks_;
                
                try {
                    task();
                } catch (...) {
                    // Игнорируем исключения
                }
                
                --active_tasks_;
                done_cv_.notify_all(); // Сообщаем shutdown(), что задача выполнена
            } else {
                // Стек пуст. Проверяем, нужно ли завершаться.
                if (shutdown_requested_.load(std::memory_order_acquire) || st.stop_requested()) {
                    return;
                }
                
                // Задач нет и завершаться рано -> засыпаем до следующего notify
                std::unique_lock lock(wake_mutex_);
                cv_.wait(lock, [this, &st] {
                    return shutdown_requested_.load(std::memory_order_relaxed) || st.stop_requested();
                });
            }
        }
    }
};