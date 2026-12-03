#include <gtest/gtest.h>
#include <thread>
#include <vector>
#include <atomic>
#include "std_engine.h"
#include "string_value.h"

TEST(MsetDeadlockTest, ConcurrentMsetWithOverlappingKeysNoDeadlock) {
    StdEngine engine(4); // 4 шарда для повышения вероятности пересечения
    
    std::atomic<bool> thread1_done{false};
    std::atomic<bool> thread2_done{false};
    std::atomic<int> success_count{0};

    auto task1 = [&]() {
        for (int i = 0; i < 1000; ++i) {
            std::vector<std::pair<std::string, std::unique_ptr<IValue>>> pairs;
            pairs.emplace_back("key_a", std::make_unique<StringValue>("1"));
            pairs.emplace_back("key_b", std::make_unique<StringValue>("2"));
            engine.mset(std::move(pairs));
            success_count++;
        }
        thread1_done = true;
    };

    auto task2 = [&]() {
        for (int i = 0; i < 1000; ++i) {
            std::vector<std::pair<std::string, std::unique_ptr<IValue>>> pairs;
            // Обратный порядок ключей! Если бы не было сортировки по индексу шарда, 
            // здесь возник бы классический дедлок (Circular Wait).
            pairs.emplace_back("key_b", std::make_unique<StringValue>("3"));
            pairs.emplace_back("key_a", std::make_unique<StringValue>("4"));
            engine.mset(std::move(pairs));
            success_count++;
        }
        thread2_done = true;
    };

    std::thread t1(task1);
    std::thread t2(task2);

    t1.join();
    t2.join();

    EXPECT_TRUE(thread1_done);
    EXPECT_TRUE(thread2_done);
    EXPECT_EQ(success_count.load(), 2000);
}