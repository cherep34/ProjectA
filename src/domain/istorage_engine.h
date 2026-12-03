#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "ivalue.h"
#include "store_iterator.h"

class IStorageEngine {
public:
    virtual ~IStorageEngine() = default;
    
    virtual void put(const std::string& key, std::unique_ptr<IValue> value) = 0;
    
    virtual IValue* get(const std::string& key) = 0;
    
    virtual bool erase(const std::string& key) = 0;
    
    virtual bool contains(const std::string& key) = 0;
    
    virtual std::size_t size() const = 0;
    virtual void clear() = 0;
    
    virtual StoreIterator begin() const = 0;
    virtual StoreIterator end() const = 0;
    
    virtual std::vector<std::string> keys_range(const std::string& from, const std::string& to) const = 0;

    virtual bool set_ttl(const std::string& key, std::chrono::steady_clock::time_point expires_at) = 0;
    virtual std::vector<std::string> get_expired_keys(std::chrono::steady_clock::time_point now) = 0;

    virtual void mset(std::vector<std::pair<std::string, std::unique_ptr<IValue>>> pairs) = 0;
};