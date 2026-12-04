#pragma once

#include <atomic>
#include <string>

// Все счётчики используют memory_order_relaxed, потому что:
//   1. Нам не нужна синхронизация с другими переменными — каждый счётчик независим.
//   2. Нам не нужен строгий порядок между инкрементами разных потоков.
//   3. Атомарность инкремента гарантирована (нет потерянных обновлений).
//   4. Более строгие порядки (acquire/release, seq_cst) дали бы те же гарантии,
//      но с большими накладными расходами (барьеры памяти).
class Metrics {
public:
    std::atomic<uint64_t> total_operations{0};   
    std::atomic<uint64_t> hits{0};               
    std::atomic<uint64_t> misses{0};            
    std::atomic<uint64_t> ttl_evictions{0};       
    
    void inc_total() noexcept {
        total_operations.fetch_add(1, std::memory_order_relaxed);
    }
    
    void inc_hits() noexcept {
        hits.fetch_add(1, std::memory_order_relaxed);
    }
    
    void inc_misses() noexcept {
        misses.fetch_add(1, std::memory_order_relaxed);
    }
    
    void inc_ttl_evictions() noexcept {
        ttl_evictions.fetch_add(1, std::memory_order_relaxed);
    }
    
    void reset() noexcept {
        total_operations.store(0, std::memory_order_relaxed);
        hits.store(0, std::memory_order_relaxed);
        misses.store(0, std::memory_order_relaxed);
        ttl_evictions.store(0, std::memory_order_relaxed);
    }
};