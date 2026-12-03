#include "shard.h"

std::unique_ptr<IValue> Shard::put(std::string key, std::unique_ptr<IValue> value) {
    std::lock_guard lock(mutex_);
    ttl_map_.erase(key);
    
    auto it = data_.find(key);
    if (it != data_.end()) {
        auto old = std::move(it->second);
        it->second = std::move(value);
        return old;
    }
    data_[std::move(key)] = std::move(value);
    return nullptr;
}

IValue* Shard::get(const std::string& key, std::chrono::steady_clock::time_point now) {
    std::lock_guard lock(mutex_);
    
    auto ttl_it = ttl_map_.find(key);
    if (ttl_it != ttl_map_.end() && now >= ttl_it->second) {
        data_.erase(key);
        ttl_map_.erase(ttl_it);
        return nullptr;
    }
    
    auto it = data_.find(key);
    if (it != data_.end()) return it->second.get();
    return nullptr;
}

bool Shard::erase(const std::string& key) {
    std::lock_guard lock(mutex_);
    ttl_map_.erase(key);
    return data_.erase(key) > 0;
}

bool Shard::contains(const std::string& key, std::chrono::steady_clock::time_point now) {
    std::lock_guard lock(mutex_);
    
    auto ttl_it = ttl_map_.find(key);
    if (ttl_it != ttl_map_.end() && now >= ttl_it->second) {
        data_.erase(key);
        ttl_map_.erase(ttl_it);
        return false;
    }
    
    return data_.count(key) > 0;
}

std::size_t Shard::size() const {
    std::lock_guard lock(mutex_);
    return data_.size();
}

bool Shard::set_ttl(const std::string& key, std::chrono::steady_clock::time_point expires_at) {
    std::lock_guard lock(mutex_);
    if (data_.count(key) == 0) return false;
    ttl_map_[key] = expires_at;
    return true;
}

std::vector<std::string> Shard::get_expired_keys(std::chrono::steady_clock::time_point now) {
    std::lock_guard lock(mutex_);
    std::vector<std::string> expired;
    
    for (auto it = ttl_map_.begin(); it != ttl_map_.end(); ) {
        if (now >= it->second) {
            expired.push_back(it->first);
            data_.erase(it->first);
            it = ttl_map_.erase(it);
        } else {
            ++it;
        }
    }
    
    return expired;
}

std::vector<std::string> Shard::snapshot_keys() const {
    std::lock_guard lock(mutex_);
    std::vector<std::string> keys;
    keys.reserve(data_.size());
    for (const auto& [k, v] : data_) {
        keys.push_back(k);
    }
    return keys;
}

void Shard::put_direct(std::string key, std::unique_ptr<IValue> value) {
    ttl_map_.erase(key);
    
    auto it = data_.find(key);
    if (it != data_.end()) {
        it->second = std::move(value);
    } else {
        data_[std::move(key)] = std::move(value);
    }
}