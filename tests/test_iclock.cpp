#include <gtest/gtest.h>
#include "iclock.h"
#include <chrono>

TEST(IClockTest, FakeClockCanBeControlled) {
    auto start_time = std::chrono::system_clock::now();
    FakeClock clock(start_time);
    
    EXPECT_EQ(clock.now(), start_time);
    
    clock.advance(std::chrono::seconds(10));
    EXPECT_EQ(clock.now(), start_time + std::chrono::seconds(10));
    
    auto new_time = start_time + std::chrono::hours(1);
    clock.set_time(new_time);
    EXPECT_EQ(clock.now(), new_time);
}

TEST(IClockTest, SystemClockReturnsRealTime) {
    SystemClock clock;
    auto before = std::chrono::system_clock::now();
    auto now = clock.now();
    auto after = std::chrono::system_clock::now();
    
    EXPECT_GE(now, before);
    EXPECT_LE(now, after);
}