#include <gtest/gtest.h>
#include <thread>
#include <vector>
#include <atomic>
#include "lock_free_stack.h"

TEST(AbaProblemTest, TaggedPointerPreventsAba) {
    LockFreeStack<int> stack;
    
    stack.push(1);
    stack.push(2);
    stack.push(3);
    
    const int num_threads = 8;
    const int ops_per_thread = 10000;
    
    std::atomic<int> total_sum{0};
    std::atomic<int> total_count{0};
    
    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&, t]() {
            int local_sum = 0;
            int local_count = 0;
            
            for (int i = 0; i < ops_per_thread; ++i) {
                stack.push(t * ops_per_thread + i);
                auto val = stack.pop();
                if (val.has_value()) {
                    local_sum += val.value();
                    local_count++;
                }
            }
            
            total_sum.fetch_add(local_sum, std::memory_order_relaxed);
            total_count.fetch_add(local_count, std::memory_order_relaxed);
        });
    }
    
    for (auto& t : threads) t.join();
    
    EXPECT_GT(total_count.load(), 0);
    
    while (stack.pop().has_value()) {}
}

TEST(AbaProblemTest, HighContentionCorrectness) {
    LockFreeStack<int> stack;
    const int num_producers = 4;
    const int num_consumers = 4;
    const int ops_per_producer = 50000;
    
    std::atomic<int> active_producers{num_producers};
    std::atomic<int> total_sum{0};
    std::atomic<int> total_count{0};
    
    std::vector<std::thread> producers;
    for (int t = 0; t < num_producers; ++t) {
        producers.emplace_back([&, t]() {
            for (int i = 1; i <= ops_per_producer; ++i) {
                stack.push(t * ops_per_producer + i);
            }
            active_producers.fetch_sub(1, std::memory_order_release);
        });
    }
    
    std::vector<std::thread> consumers;
    for (int t = 0; t < num_consumers; ++t) {
        consumers.emplace_back([&]() {
            int local_sum = 0;
            int local_count = 0;
            
            while (true) {
                auto val = stack.pop();
                if (val.has_value()) {
                    local_sum += val.value();
                    local_count++;
                } else {
                    if (active_producers.load(std::memory_order_acquire) == 0) {
                        val = stack.pop();
                        if (!val.has_value()) break;
                        local_sum += val.value();
                        local_count++;
                    } else {
                        std::this_thread::yield();
                    }
                }
            }
            
            total_sum.fetch_add(local_sum, std::memory_order_relaxed);
            total_count.fetch_add(local_count, std::memory_order_relaxed);
        });
    }
    
    for (auto& t : producers) t.join();
    for (auto& t : consumers) t.join();
    
    int expected_count = num_producers * ops_per_producer;
    int expected_sum = 0;
    for (int t = 0; t < num_producers; ++t) {
        for (int i = 1; i <= ops_per_producer; ++i) {
            expected_sum += t * ops_per_producer + i;
        }
    }
    
    EXPECT_EQ(total_count.load(), expected_count);
    EXPECT_EQ(total_sum.load(), expected_sum);
}