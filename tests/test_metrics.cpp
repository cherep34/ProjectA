#include <gtest/gtest.h>
#include <thread>
#include <vector>
#include "metrics.h"

TEST(MetricsTest, BasicCounting) {
    Metrics m;
    m.inc_total();
    m.inc_total();
    m.inc_hits();
    m.inc_misses();
    
    EXPECT_EQ(m.total_operations.load(std::memory_order_relaxed), 2);
    EXPECT_EQ(m.hits.load(std::memory_order_relaxed), 1);
    EXPECT_EQ(m.misses.load(std::memory_order_relaxed), 1);
}

TEST(MetricsTest, ConcurrentIncrements) {
    Metrics m;
    const int num_threads = 8;
    const int ops_per_thread = 100000; // 100к операций на поток
    
    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&m]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                m.inc_total();
                m.inc_hits();
            }
        });
    }
    
    for (auto& t : threads) t.join();
    
    // Проверка на отсутствие потерянных обновлений
    EXPECT_EQ(m.total_operations.load(std::memory_order_relaxed), num_threads * ops_per_thread);
    EXPECT_EQ(m.hits.load(std::memory_order_relaxed), num_threads * ops_per_thread);
}

TEST(MetricsTest, Reset) {
    Metrics m;
    m.inc_total();
    m.inc_hits();
    m.reset();
    
    EXPECT_EQ(m.total_operations.load(std::memory_order_relaxed), 0);
    EXPECT_EQ(m.hits.load(std::memory_order_relaxed), 0);
}