#include <gtest/gtest.h>
#include "thread_pool.h"
#include <atomic>
#include <chrono>
#include <future>
#include <thread>

TEST(ThreadPoolTest, BasicExecution) {
    ThreadPool pool(4);
    std::atomic<int> counter{0};

    for (int i = 0; i < 100; ++i) {
        pool.submit([&counter] { counter.fetch_add(1, std::memory_order_relaxed); });
    }

    // Graceful shutdown в деструкторе дождётся всех задач.
    pool.shutdown();
    EXPECT_EQ(counter.load(), 100);
}

TEST(ThreadPoolTest, DefaultSizeUsesHardwareConcurrency) {
    ThreadPool pool; // без аргументов
    std::size_t expected = std::thread::hardware_concurrency();
    if (expected == 0) expected = 1;
    EXPECT_EQ(pool.size(), expected);
}

TEST(ThreadPoolTest, RejectsTasksAfterShutdown) {
    ThreadPool pool(2);
    pool.shutdown();

    EXPECT_THROW(pool.submit([] {}), std::runtime_error);
}

TEST(ThreadPoolTest, FinishesPendingTasksOnDestruction) {
    std::atomic<int> counter{0};
    {
        ThreadPool pool(2);
        for (int i = 0; i < 50; ++i) {
            pool.submit([&counter] {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                counter.fetch_add(1, std::memory_order_relaxed);
            });
        }
        // Деструктор должен дождаться всех задач.
    }
    EXPECT_EQ(counter.load(), 50);
}

TEST(ThreadPoolTest, NoDeadlockOnConcurrentSubmit) {
    ThreadPool pool(4);
    std::atomic<int> counter{0};

    std::vector<std::thread> producers;
    for (int p = 0; p < 4; ++p) {
        producers.emplace_back([&] {
            for (int i = 0; i < 1000; ++i) {
                pool.submit([&counter] { counter.fetch_add(1, std::memory_order_relaxed); });
            }
        });
    }
    for (auto& t : producers) t.join();

    pool.shutdown();
    EXPECT_EQ(counter.load(), 4000);
}