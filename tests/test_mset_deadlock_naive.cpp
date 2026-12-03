#include <gtest/gtest.h>
#include <thread>
#include <vector>
#include <atomic>
#include <future>
#include <latch>
#include "std_engine.h"
#include "string_value.h"
#include "shard_hash.h"

TEST(MsetDeadlockNaiveTest, NaiveImplementationCausesDeadlock) {
    // Используем 2 шарда для гарантированного пересечения
    StdEngine engine(2);
    
    // Подбираем ключи, которые попадают в РАЗНЫЕ шарды
    std::string key_a = "key_a";
    std::string key_b = "key_b";
    
    // Проверяем, что ключи попадают в разные шарды
    std::size_t shard_a = shard_hash(key_a, 2);
    std::size_t shard_b = shard_hash(key_b, 2);
    
    // Если ключи попадают в один шард, меняем их
    if (shard_a == shard_b) {
        key_b = "key_b_different";
        shard_b = shard_hash(key_b, 2);
    }
    
    // Убеждаемся, что ключи в разных шардах
    ASSERT_NE(shard_a, shard_b) << "Keys must be in different shards";
    
    std::atomic<bool> thread1_done{false};
    std::atomic<bool> thread2_done{false};
    
    // Используем latch для одновременного старта потоков
    std::latch start_latch(2);
    
    // Поток 1: MSET в порядке [key_a, key_b]
    auto task1 = [&]() {
        start_latch.count_down();
        start_latch.wait();
        
        for (int i = 0; i < 10000; ++i) {
            std::vector<std::pair<std::string, std::unique_ptr<IValue>>> pairs;
            pairs.emplace_back(key_a, std::make_unique<StringValue>("1"));
            pairs.emplace_back(key_b, std::make_unique<StringValue>("2"));
            engine.mset(std::move(pairs));
        }
        thread1_done = true;
    };
    
    // Поток 2: MSET в обратном порядке [key_b, key_a]
    auto task2 = [&]() {
        start_latch.count_down();
        start_latch.wait();
        
        for (int i = 0; i < 10000; ++i) {
            std::vector<std::pair<std::string, std::unique_ptr<IValue>>> pairs;
            pairs.emplace_back(key_b, std::make_unique<StringValue>("3"));
            pairs.emplace_back(key_a, std::make_unique<StringValue>("4"));
            engine.mset(std::move(pairs));
        }
        thread2_done = true;
    };
    
    // Запускаем потоки
    std::thread t1(task1);
    std::thread t2(task2);
    
    // Ждём максимум 2 секунды
    auto future1 = std::async(std::launch::async, [&] { t1.join(); });
    auto future2 = std::async(std::launch::async, [&] { t2.join(); });
    
    auto status1 = future1.wait_for(std::chrono::seconds(2));
    auto status2 = future2.wait_for(std::chrono::seconds(2));
    
    // Если хотя бы один поток не завершился за 2 секунды — это дедлок!
    bool deadlock_detected = (status1 == std::future_status::timeout) || 
                             (status2 == std::future_status::timeout);
    
    EXPECT_TRUE(deadlock_detected) << "Deadlock was expected but did not occur";
    
    // Если дедлока не было, потоки завершились нормально
    if (!deadlock_detected) {
        t1.join();
        t2.join();
    }
}