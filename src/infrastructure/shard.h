#pragma once

#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include "ivalue.h"

// Один шард хранилища: данные + TTL + собственный мьютекс.
// Все операции блокируют только этот шард, обеспечивая локальность данных.
class Shard {
private:
    mutable std::mutex mutex_;
    std::map<std::string, std::unique_ptr<IValue>> data_;
    std::map<std::string, std::chrono::steady_clock::time_point> ttl_map_;

public:

    std::unique_ptr<IValue> put(std::string key, std::unique_ptr<IValue> value);

    IValue* get(const std::string& key, std::chrono::steady_clock::time_point now);

    bool erase(const std::string& key);

    bool contains(const std::string& key, std::chrono::steady_clock::time_point now);
    
    std::size_t size() const;
    
    bool set_ttl(const std::string& key, std::chrono::steady_clock::time_point expires_at);
    
    std::vector<std::string> get_expired_keys(std::chrono::steady_clock::time_point now);

    std::vector<std::string> snapshot_keys() const;

    std::mutex& get_mutex() { return mutex_; }
    
    void put_direct(std::string key, std::unique_ptr<IValue> value);
};