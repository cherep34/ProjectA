#include <chrono>
#include <iostream>
#include <thread>
#include <vector>
#include <atomic>
#include <random>
#include "std_engine.h"
#include "string_value.h"

void benchmark_engine(int num_threads, int num_shards, int ops_per_thread) {
    auto engine = std::make_unique<StdEngine>(num_shards);
    std::atomic<int> total_ops{0};
    std::atomic<bool> start{false};
    
    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&, t]() {
            std::mt19937 rng(t * 1000);
            std::uniform_int_distribution<> key_dist(0, 10000);
            
            // Ждём сигнала старта
            while (!start.load()) {
                std::this_thread::yield();
            }
            
            for (int i = 0; i < ops_per_thread; ++i) {
                std::string key = "key_" + std::to_string(key_dist(rng));
                if (i % 2 == 0) {
                    engine->put(key, std::make_unique<StringValue>("value"));
                } else {
                    engine->get(key);
                }
                total_ops.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }
    
    auto start_time = std::chrono::high_resolution_clock::now();
    start.store(true);
    
    for (auto& t : threads) {
        t.join();
    }
    
    auto end_time = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
    
    double ops_per_sec = (total_ops.load() * 1000.0) / duration.count();
    
    std::cout << "Threads: " << num_threads 
              << ", Shards: " << num_shards
              << ", Ops: " << total_ops.load()
              << ", Time: " << duration.count() << "ms"
              << ", Ops/sec: " << static_cast<int>(ops_per_sec) << "\n";
}

int main() {
    const int ops_per_thread = 100000;
    
    std::cout << "=== Benchmark: 1 shard (global mutex) ===\n";
    for (int threads : {1, 2, 4, 8}) {
        benchmark_engine(threads, 1, ops_per_thread);
    }
    
    std::cout << "\n=== Benchmark: 16 shards (sharded mutexes) ===\n";
    for (int threads : {1, 2, 4, 8}) {
        benchmark_engine(threads, 16, ops_per_thread);
    }
    
    return 0;
}