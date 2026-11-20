#pragma once

#include <chrono>

class IClock {
public:
    virtual ~IClock() = default;
    virtual std::chrono::system_clock::time_point now() const = 0;
};

class SystemClock : public IClock {
public:
    std::chrono::system_clock::time_point now() const override {
        return std::chrono::system_clock::now();
    }
};

class FakeClock : public IClock {
private:
    std::chrono::system_clock::time_point current_time_;
public:
    explicit FakeClock(std::chrono::system_clock::time_point start = std::chrono::system_clock::now())
        : current_time_(start) {}
    
    std::chrono::system_clock::time_point now() const override {
        return current_time_;
    }
    
    void set_time(std::chrono::system_clock::time_point t) {
        current_time_ = t;
    }
    
    void advance(std::chrono::seconds s) {
        current_time_ += s;
    }
};