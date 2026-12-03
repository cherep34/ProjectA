#pragma once

#include <chrono>
#include <mutex>

class IClock {
public:
    virtual ~IClock() = default;
    virtual std::chrono::steady_clock::time_point now() const = 0;
};

class SystemClock : public IClock {
public:
    std::chrono::steady_clock::time_point now() const override {
        return std::chrono::steady_clock::now();
    }
};

class FakeClock : public IClock {
private:
    mutable std::mutex mutex_; 
    std::chrono::steady_clock::time_point current_time_;

public:
    explicit FakeClock(std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now())
        : current_time_(start) {}
    
    std::chrono::steady_clock::time_point now() const override {
        std::lock_guard lock(mutex_); 
        return current_time_;
    }
    
    void set_time(std::chrono::steady_clock::time_point t) {
        std::lock_guard lock(mutex_); 
        current_time_ = t;
    }
    
    void advance(std::chrono::milliseconds ms) {
        std::lock_guard lock(mutex_); 
        current_time_ += ms;
    }
};