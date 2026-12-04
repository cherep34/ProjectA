#pragma once

#include <string>
#include <optional>
#include <utility>
#include <vector>
#include <memory>
#include <ranges>
#include <algorithm>
#include <chrono>
#include <unordered_map>
#include <future>
#include <thread>
#include "server_config.h"
#include <atomic>
#include "metrics.h"
#include "ivalue.h"
#include "store_iterator.h"
#include "key_like.h"
#include "istorage_engine.h"
#include "i_event_publisher.h"

class Store {
private:
    std::unique_ptr<IStorageEngine> engine;
    std::unique_ptr<IEventPublisher> publisher_;
    
    std::unordered_map<std::string, std::chrono::steady_clock::time_point> ttl_map_;

    std::vector<std::jthread> background_tasks_;

    std::shared_ptr<Metrics> metrics_;

    std::atomic<std::shared_ptr<ServerConfig>> config_{std::make_shared<ServerConfig>()};
    
    void swap(Store& other) noexcept {
        std::swap(engine, other.engine);
        std::swap(publisher_, other.publisher_);
        std::swap(ttl_map_, other.ttl_map_);
        std::swap(metrics_, other.metrics_);
    }
    
    static bool match_pattern(const std::string& key, const std::string& pattern) {
        if (pattern == "*") return true;
        if (pattern.size() > 1 && pattern.back() == '*') {
            std::string_view prefix(pattern.data(), pattern.size() - 1);
            return std::string_view(key).starts_with(prefix);
        }
        return key == pattern;
    }
    
    std::vector<std::string> all_keys() const {
        std::vector<std::string> keys;
        for (auto it = engine->begin(); it != engine->end(); ++it) {
            keys.push_back(*it);
        }
        return keys;
    }
    
    void emit_event(const std::string& key, const std::string& event_type, const std::string& payload) {
        if (publisher_) {
            publisher_->publish(key, event_type, payload);
        }
    }
    
    bool check_and_remove_expired(const std::string& key) {
        auto it = ttl_map_.find(key);
        if (it != ttl_map_.end()) {
            if (std::chrono::steady_clock::now() >= it->second) {
                engine->erase(key);
                ttl_map_.erase(it);
                emit_event(key, "KeyExpired", "TTL");
                return true;
            }
        }
        return false;
    }
    
public:
    Store() = delete;
    
    explicit Store(std::unique_ptr<IStorageEngine> eng,
                   std::unique_ptr<IEventPublisher> publisher = nullptr)
        : engine(std::move(eng))
        , publisher_(std::move(publisher))
        , metrics_(std::make_shared<Metrics>()) {} 
    
    Store(const Store&) = delete;
    Store& operator=(const Store&) = delete;
    Store(Store&& other) noexcept { swap(other); }
    Store& operator=(Store&& other) noexcept { swap(other); return *this; }
    
    StoreIterator begin() const { return engine->begin(); }
    StoreIterator end() const { return engine->end(); }
    
    template<KeyLike K>
    void set(const K& key, std::unique_ptr<IValue> value) {
        metrics_->inc_total(); 
        std::string key_str(to_string_view(key));
        engine->put(key_str, std::move(value));
        ttl_map_.erase(key_str);
        emit_event(key_str, "KeyChanged", "SET");
    }
    
    template<KeyLike K>
    std::optional<IValue*> get(const K& key) {
        metrics_->inc_total();
        std::string key_str(to_string_view(key));
        
        if (check_and_remove_expired(key_str)) {
            metrics_->inc_misses();
            return std::nullopt;
        }
        
        IValue* ptr = engine->get(key_str);
        if (ptr) {
            metrics_->inc_hits(); 
            return ptr;
        }
        metrics_->inc_misses();
        return std::nullopt;
    }
    
    template<KeyLike K>
    bool del(const K& key) {
        metrics_->inc_total(); // <-- Метрика
        std::string key_str(to_string_view(key));
        ttl_map_.erase(key_str);
        bool erased = engine->erase(key_str);
        if (erased) {
            emit_event(key_str, "KeyDeleted", "DEL");
        } else {
            metrics_->inc_misses(); 
        }
        return erased;
    }
    
    template<KeyLike K>
    bool expire(const K& key, std::chrono::seconds seconds) {
        metrics_->inc_total(); // <-- Метрика
        std::string key_str(to_string_view(key));
        if (!engine->contains(key_str)) {
            return false;
        }
        ttl_map_[key_str] = std::chrono::steady_clock::now() + seconds;
        return true;
    }
    
    std::size_t size() const { return engine->size(); }
    
    void mset(std::vector<std::pair<std::string, std::unique_ptr<IValue>>> pairs) {
        for (const auto& [key, value] : pairs) {
            metrics_->inc_total(); // <-- Метрика для каждой пары
            emit_event(key, "KeyChanged", "MSET");
        }
        engine->mset(std::move(pairs));
    }
    
    template<KeyLike K>
    std::vector<std::string> keys(const K& pattern, std::size_t limit = 0) const {
        std::string pat(pattern);
        auto all = all_keys();
        
        auto view = all | std::views::filter([&pat](const std::string& key) {
            return match_pattern(key, pat);
        });
        
        if (limit > 0) {
            return (view | std::views::take(limit)) | std::ranges::to<std::vector<std::string>>();
        }
        return view | std::ranges::to<std::vector<std::string>>();
    }
    
    std::vector<std::string> sorted_keys_by_length() const {
        auto keys_vec = all_keys();
        std::ranges::sort(keys_vec, {}, &std::string::size);
        return keys_vec;
    }
    
    std::vector<std::string> sorted_keys_by_length_lambda() const {
        auto keys_vec = all_keys();
        std::ranges::sort(keys_vec, [](const std::string& a, const std::string& b) {
            return a.size() < b.size();
        });
        return keys_vec;
    }

    std::vector<std::string> keys_range(const std::string& from, const std::string& to) const {
        return engine->keys_range(from, to);
    }

    std::future<std::string> compact() {
        std::packaged_task<std::string()> task([this]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            return "Compaction completed successfully";
        });
        std::future<std::string> future = task.get_future();
        background_tasks_.emplace_back(std::move(task));
        return future;
    }

    std::shared_ptr<Metrics> get_metrics() const {
        return metrics_;
    }

    void set_config(std::shared_ptr<ServerConfig> new_config) {
        // Использует memory_order_release, чтобы гарантировать:
        // все записи в новый объект ServerConfig будут видны потоку,
        // который прочитает этот указатель с acquire.
        config_.store(std::move(new_config), std::memory_order_release);
    }
    
    std::shared_ptr<ServerConfig> get_config() const {
        // Использует memory_order_acquire, чтобы синхронизироваться с release-записью.
        // Гарантирует, что все поля прочитанного объекта актуальны.
        return config_.load(std::memory_order_acquire);
    }
};