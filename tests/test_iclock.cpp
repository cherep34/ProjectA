#include <gtest/gtest.h>
#include <chrono>
#include "iclock.h"

TEST(IClockTest, FakeClockCanBeControlled) {
    auto start_time = std::chrono::steady_clock::now();
    FakeClock clock(start_time);
    
    EXPECT_EQ(clock.now(), start_time);
    
    clock.advance(std::chrono::milliseconds(100));
    EXPECT_EQ(clock.now(), start_time + std::chrono::milliseconds(100));
}

TEST(IClockTest, SystemClockReturnsRealTime) {
    SystemClock clock;
    auto before = std::chrono::steady_clock::now();
    auto now = clock.now();
    auto after = std::chrono::steady_clock::now();
    
    EXPECT_LE(before, now);
    EXPECT_LE(now, after);
}