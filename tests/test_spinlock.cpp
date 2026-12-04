#include <gtest/gtest.h>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include "spinlock.h"

TEST(SpinLockTest, BasicLockUnlock) {
    SpinLock lock;
    int counter = 0;
    
    lock.lock();
    counter++;
    lock.unlock();
    
    EXPECT_EQ(counter, 1);
}

TEST(SpinLockTest, TryLock) {
    SpinLock lock;
    
    EXPECT_TRUE(lock.try_lock());   // Первая попытка успешна
    EXPECT_FALSE(lock.try_lock());  // Вторая — блокировка уже занята
    
    lock.unlock();
    EXPECT_TRUE(lock.try_lock());   // После unlock — снова можно захватить
    lock.unlock();
}

TEST(SpinLockTest, GuardRAII) {
    SpinLock lock;
    int counter = 0;
    
    {
        SpinLockGuard guard(lock);
        counter++;
    } // guard автоматически освобождает блокировку
    
    // Должны снова мочь захватить
    EXPECT_TRUE(lock.try_lock());
    lock.unlock();
    EXPECT_EQ(counter, 1);
}

TEST(SpinLockTest, ConcurrentIncrements) {
    SpinLock lock;
    int counter = 0;
    const int num_threads = 8;
    const int ops_per_thread = 100000;
    
    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                SpinLockGuard guard(lock);
                counter++;
            }
        });
    }
    
    for (auto& t : threads) t.join();
    
    EXPECT_EQ(counter, num_threads * ops_per_thread);
}

// Бенчмарк: SpinLock vs std::mutex на коротких критических секциях
TEST(SpinLockTest, SpinLockVsMutexShortCritical) {
    const int num_threads = 4;
    const int ops_per_thread = 1000000;
    
    // Тест SpinLock
    {
        SpinLock lock;
        int counter = 0;
        auto start = std::chrono::high_resolution_clock::now();
        
        std::vector<std::thread> threads;
        for (int t = 0; t < num_threads; ++t) {
            threads.emplace_back([&]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    SpinLockGuard guard(lock);
                    counter++; // Очень короткая критическая секция
                }
            });
        }
        for (auto& t : threads) t.join();
        
        auto end = std::chrono::high_resolution_clock::now();
        auto spinlock_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
        
        EXPECT_EQ(counter, num_threads * ops_per_thread);
        std::cout << "SpinLock (short critical): " << spinlock_ms << " ms\n";
    }
    
    // Тест std::mutex
    {
        std::mutex mtx;
        int counter = 0;
        auto start = std::chrono::high_resolution_clock::now();
        
        std::vector<std::thread> threads;
        for (int t = 0; t < num_threads; ++t) {
            threads.emplace_back([&]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    std::lock_guard<std::mutex> guard(mtx);
                    counter++; // Очень короткая критическая секция
                }
            });
        }
        for (auto& t : threads) t.join();
        
        auto end = std::chrono::high_resolution_clock::now();
        auto mutex_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
        
        EXPECT_EQ(counter, num_threads * ops_per_thread);
        std::cout << "std::mutex (short critical): " << mutex_ms << " ms\n";
    }
}

// Бенчмарк: SpinLock vs std::mutex на длинных критических секциях
TEST(SpinLockTest, SpinLockVsMutexLongCritical) {
    const int num_threads = 4;
    const int ops_per_thread = 1000;
    
    // Тест SpinLock
    {
        SpinLock lock;
        int counter = 0;
        auto start = std::chrono::high_resolution_clock::now();
        
        std::vector<std::thread> threads;
        for (int t = 0; t < num_threads; ++t) {
            threads.emplace_back([&]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    SpinLockGuard guard(lock);
                    counter++;
                    // Длинная критическая секция: имитация работы
                    volatile int x = 0;
                    for (int j = 0; j < 10000; ++j) x += j;
                }
            });
        }
        for (auto& t : threads) t.join();
        
        auto end = std::chrono::high_resolution_clock::now();
        auto spinlock_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
        
        EXPECT_EQ(counter, num_threads * ops_per_thread);
        std::cout << "SpinLock (long critical): " << spinlock_ms << " ms\n";
    }
    
    // Тест std::mutex
    {
        std::mutex mtx;
        int counter = 0;
        auto start = std::chrono::high_resolution_clock::now();
        
        std::vector<std::thread> threads;
        for (int t = 0; t < num_threads; ++t) {
            threads.emplace_back([&]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    std::lock_guard<std::mutex> guard(mtx);
                    counter++;
                    // Длинная критическая секция: имитация работы
                    volatile int x = 0;
                    for (int j = 0; j < 10000; ++j) x += j;
                }
            });
        }
        for (auto& t : threads) t.join();
        
        auto end = std::chrono::high_resolution_clock::now();
        auto mutex_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
        
        EXPECT_EQ(counter, num_threads * ops_per_thread);
        std::cout << "std::mutex (long critical): " << mutex_ms << " ms\n";
    }
}