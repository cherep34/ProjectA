#include <gtest/gtest.h>
#include <thread>
#include <chrono>
#include <vector>
#include <string>
#include <tuple>

#include "ttl_reaper.h"
#include "std_engine.h"
#include "string_value.h"
#include "i_event_publisher.h"
#include "iclock.h"

// Простой mock publisher
class MockPublisher : public IEventPublisher {
public:
    std::vector<std::tuple<std::string, std::string, std::string>> events;
    
    void publish(const std::string& key, const std::string& type, const std::string& payload) override {
        events.emplace_back(key, type, payload);
    }
};

TEST(TtlReaperTest, RemovesExpiredKeysAndPublishesEvent) {
    StdEngine engine(4);
    FakeClock clock;
    MockPublisher publisher;
    
    // Устанавливаем ключ с TTL = 100ms
    engine.put("temp", std::make_unique<StringValue>("value"));
    auto expires_at = clock.now() + std::chrono::milliseconds(100);
    engine.set_ttl("temp", expires_at);
    
    // Создаём reaper с интервалом 10ms
    TtlReaper reaper(engine, &publisher, clock, std::chrono::milliseconds(10));
    
    // Двигаем время вперёд на 200ms (ключ истёк)
    clock.advance(std::chrono::milliseconds(200));
    
    // Будим reaper
    reaper.wake_up();
    
    // Даём БОЛЬШЕ времени на обработку (под TSan всё медленнее)
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    // Проверяем, что ключ удалён
    EXPECT_FALSE(engine.contains("temp"));
    
    // Проверяем, что событие опубликовано
    ASSERT_EQ(publisher.events.size(), 1u);
    EXPECT_EQ(std::get<0>(publisher.events[0]), "temp");
    EXPECT_EQ(std::get<1>(publisher.events[0]), "KeyExpired");
    EXPECT_EQ(std::get<2>(publisher.events[0]), "TTL");
}

TEST(TtlReaperTest, DoesNotRemoveNonExpiredKeys) {
    StdEngine engine(4);
    FakeClock clock;
    MockPublisher publisher;
    
    // Устанавливаем ключ с TTL = 10 секунд
    engine.put("long_lived", std::make_unique<StringValue>("value"));
    auto expires_at = clock.now() + std::chrono::seconds(10);
    engine.set_ttl("long_lived", expires_at);
    
    TtlReaper reaper(engine, &publisher, clock, std::chrono::milliseconds(10));
    
    // Двигаем время всего на 100ms — ключ ещё не истёк
    clock.advance(std::chrono::milliseconds(100));
    reaper.wake_up();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    
    // Ключ должен остаться
    EXPECT_TRUE(engine.contains("long_lived"));
    EXPECT_TRUE(publisher.events.empty());
}

TEST(TtlReaperTest, GracefulShutdown) {
    StdEngine engine(4);
    FakeClock clock;
    MockPublisher publisher;
    
    {
        TtlReaper reaper(engine, &publisher, clock, std::chrono::milliseconds(10));
        // Деструктор должен корректно остановить поток
    }
    // Если мы дошли до этой точки без зависания — тест пройден
    SUCCEED();
}