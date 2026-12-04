#include <gtest/gtest.h>
#include <thread>
#include <vector>
#include <atomic>
#include <stack>
#include <mutex>
#include <chrono>
#include "lock_free_stack.h"

TEST(LockFreeStackTest, BasicPushPop) {
    LockFreeStack<int> stack;
    
    stack.push(1);
    stack.push(2);
    stack.push(3);
    
    EXPECT_EQ(stack.pop(), 3);  // LIFO
    EXPECT_EQ(stack.pop(), 2);
    EXPECT_EQ(stack.pop(), 1);
    EXPECT_EQ(stack.pop(), std::nullopt);  // стек пуст
}

TEST(LockFreeStackTest, EmptyPop) {
    LockFreeStack<int> stack;
    EXPECT_EQ(stack.pop(), std::nullopt);
}

TEST(LockFreeStackTest, ConcurrentPushPop) {
    LockFreeStack<int> stack;
    const int num_producers = 4;
    const int num_consumers = 4;
    const int ops_per_producer = 10000;
    
    std::atomic<int> active_producers{num_producers};
    std::atomic<int> total_sum{0};
    std::atomic<int> total_count{0};
    
    // Продюсеры: добавляют числа
    std::vector<std::thread> producers;
    for (int t = 0; t < num_producers; ++t) {
        producers.emplace_back([&, t]() {
            for (int i = 1; i <= ops_per_producer; ++i) {
                stack.push(t * ops_per_producer + i);
            }
            active_producers.fetch_sub(1, std::memory_order_release);
        });
    }
    
    // Консьюмеры: извлекают числа и суммируют их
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
                    // Стек пуст. Проверяем, остались ли активные продюсеры.
                    if (active_producers.load(std::memory_order_acquire) == 0) {
                        // Все продюсеры закончили. Делаем финальную попытку pop,
                        // чтобы не пропустить элементы, добавленные между нашей
                        // проверкой и этим моментом.
                        val = stack.pop();
                        if (!val.has_value()) {
                            break;  // действительно всё, выходим
                        }
                        local_sum += val.value();
                        local_count++;
                    } else {
                        // Продюсеры ещё работают — уступаем CPU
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
    
    // Проверяем, что все числа были извлечены ровно один раз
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

TEST(LockFreeStackTest, ConcurrentPushOnly) {
    LockFreeStack<int> stack;
    const int num_threads = 8;
    const int ops_per_thread = 100000;
    
    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                stack.push(t * ops_per_thread + i);
            }
        });
    }
    
    for (auto& t : threads) t.join();
    
    // Подсчитываем количество элементов
    int count = 0;
    while (stack.pop().has_value()) {
        count++;
    }
    
    EXPECT_EQ(count, num_threads * ops_per_thread);
}

// Бенчмарк: LockFreeStack vs std::stack с мьютексом
TEST(LockFreeStackTest, BenchmarkVsMutexStack) {
    const int ops_per_thread = 500000;
    
    for (int num_threads : {2, 4, 8}) {
        std::cout << "\n--- Benchmark with " << num_threads << " threads ---\n";
        
        // Тест LockFreeStack
        {
            LockFreeStack<int> stack;
            auto start = std::chrono::high_resolution_clock::now();
            
            std::vector<std::thread> threads;
            for (int t = 0; t < num_threads; ++t) {
                threads.emplace_back([&]() {
                    for (int i = 0; i < ops_per_thread; ++i) {
                        stack.push(i);
                        stack.pop();
                    }
                });
            }
            for (auto& t : threads) t.join();
            
            auto end = std::chrono::high_resolution_clock::now();
            auto lockfree_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
            std::cout << "LockFreeStack (tagged pointer): " << lockfree_ms << " ms\n";
        }
        
        // Тест std::stack с мьютексом
        {
            std::stack<int> stack;
            std::mutex mtx;
            auto start = std::chrono::high_resolution_clock::now();
            
            std::vector<std::thread> threads;
            for (int t = 0; t < num_threads; ++t) {
                threads.emplace_back([&]() {
                    for (int i = 0; i < ops_per_thread; ++i) {
                        {
                            std::lock_guard<std::mutex> guard(mtx);
                            stack.push(i);
                        }
                        {
                            std::lock_guard<std::mutex> guard(mtx);
                            if (!stack.empty()) stack.pop();
                        }
                    }
                });
            }
            for (auto& t : threads) t.join();
            
            auto end = std::chrono::high_resolution_clock::now();
            auto mutex_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
            std::cout << "std::stack + mutex:             " << mutex_ms << " ms\n";
        }
    }
}