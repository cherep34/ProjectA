#include <gtest/gtest.h>
#include <chrono>
#include <future>
#include "store.h"
#include "std_engine.h"

TEST(StoreCompactTest, CompactReturnsFutureAndDoesNotBlock) {
    auto engine = std::make_unique<StdEngine>();
    Store store(std::move(engine));
    
    auto start = std::chrono::steady_clock::now();
    
    // Вызов compact() должен вернуть управление немедленно
    std::future<std::string> future = store.compact();
    
    auto end = std::chrono::steady_clock::now();
    auto duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    // 1. Подтверждение получено сразу (менее чем за 10 мс)
    EXPECT_LT(duration_ms, 10) << "compact() blocked for " << duration_ms << " ms";
    
    // 2. Результат ещё не готов (задача выполняется в фоне)
    EXPECT_EQ(future.wait_for(std::chrono::milliseconds(0)), std::future_status::timeout);
    
    // 3. Ждём завершения и проверяем результат
    std::string result = future.get();
    EXPECT_EQ(result, "Compaction completed successfully");
}

TEST(StoreCompactTest, MultipleCompactionsRunConcurrently) {
    auto engine = std::make_unique<StdEngine>();
    Store store(std::move(engine));
    
    auto start = std::chrono::steady_clock::now();
    
    // Запускаем 3 задачи компактизации параллельно
    auto f1 = store.compact();
    auto f2 = store.compact();
    auto f3 = store.compact();
    
    // Ждём все три
    f1.get();
    f2.get();
    f3.get();
    
    auto end = std::chrono::steady_clock::now();
    auto duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    // Если бы они выполнялись последовательно, это заняло бы ~300 мс.
    // Параллельное выполнение займёт около 100-150 мс.
    EXPECT_LT(duration_ms, 200) << "Compactions did not run concurrently, took " << duration_ms << " ms";
}