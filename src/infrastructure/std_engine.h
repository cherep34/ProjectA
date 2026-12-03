#pragma once

#include "istorage_engine.h"
#include "shard.h"
#include "shard_hash.h"
#include "store_iterator.h"
#include <vector>
#include <memory>
#include <algorithm>

class StdEngine : public IStorageEngine {
private:
    std::vector<std::unique_ptr<Shard>> shards_;
    std::size_t num_shards_;
    
    std::size_t shard_index(const std::string& key) const {
        return shard_hash(key, num_shards_);
    }
    
    Shard& get_shard(const std::string& key) {
        return *shards_[shard_index(key)];
    }
    
    const Shard& get_shard(const std::string& key) const {
        return *shards_[shard_index(key)];
    }
    
public:
    explicit StdEngine(std::size_t num_shards = 16)
        : num_shards_(num_shards > 0 ? num_shards : 1) {
        shards_.reserve(num_shards_);
        for (std::size_t i = 0; i < num_shards_; ++i) {
            shards_.push_back(std::make_unique<Shard>());
        }
    }
    
    void put(const std::string& key, std::unique_ptr<IValue> value) override {
        get_shard(key).put(key, std::move(value));
    }
    
    IValue* get(const std::string& key) override {
        auto now = std::chrono::steady_clock::now();
        return get_shard(key).get(key, now);
    }
    
    bool erase(const std::string& key) override {
        return get_shard(key).erase(key);
    }
    
    bool contains(const std::string& key) override {
        auto now = std::chrono::steady_clock::now();
        return get_shard(key).contains(key, now);
    }
    
    std::size_t size() const override {
        std::size_t total = 0;
        for (const auto& shard : shards_) {
            total += shard->size();
        }
        return total;
    }
    
    void clear() override {
        for (auto& shard : shards_) {
            shard = std::make_unique<Shard>();
        }
    }
    
    StoreIterator begin() const override {
        auto keys = std::make_shared<std::vector<std::string>>();
        for (const auto& shard : shards_) {
            auto k = shard->snapshot_keys();
            keys->insert(keys->end(), k.begin(), k.end());
        }
        std::sort(keys->begin(), keys->end());
        return StoreIterator(keys, 0); 
    }
    
    StoreIterator end() const override {
        return StoreIterator(nullptr, 0);
    }
    
    std::vector<std::string> keys_range(const std::string& from, const std::string& to) const override {
        std::vector<std::string> result;
        for (const auto& shard : shards_) {
            auto keys = shard->snapshot_keys();
            for (const auto& k : keys) {
                if (k >= from && k <= to) {
                    result.push_back(k);
                }
            }
        }
        std::sort(result.begin(), result.end());
        return result;
    }
    
    bool set_ttl(const std::string& key, std::chrono::steady_clock::time_point expires_at) override {
        return get_shard(key).set_ttl(key, expires_at);
    }
    
    std::vector<std::string> get_expired_keys(std::chrono::steady_clock::time_point now) override {
        std::vector<std::string> all_expired;
        for (auto& shard : shards_) {
            auto expired = shard->get_expired_keys(now);
            all_expired.insert(all_expired.end(), expired.begin(), expired.end());
        }
        return all_expired;
    }

    void mset(std::vector<std::pair<std::string, std::unique_ptr<IValue>>> pairs) override {
        if (pairs.empty()) return;
        
        // ❌ НАИВНАЯ РЕАЛИЗАЦИЯ: захватываем мьютексы в порядке следования ключей
        // и удерживаем их все одновременно. Это может вызвать дедлок!
        
        std::vector<Shard*> unique_shards;
        for (const auto& [key, value] : pairs) {
            Shard* shard = &get_shard(key);
            if (std::find(unique_shards.begin(), unique_shards.end(), shard) == unique_shards.end()) {
                unique_shards.push_back(shard);
            }
        }
        
        std::vector<std::unique_lock<std::mutex>> locks;
        for (Shard* shard : unique_shards) {
            locks.emplace_back(shard->get_mutex());
        }
        
        for (auto& [key, value] : pairs) {
            get_shard(key).put_direct(std::move(key), std::move(value));
        }
    }
};