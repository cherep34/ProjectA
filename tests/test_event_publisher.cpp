#include <gtest/gtest.h>
#include <thread>
#include "store.h"
#include "std_engine.h"
#include "mock_event_publisher.h"
#include "string_value.h"

TEST(EventPublisherTest, SetPublishesKeyChanged) {
    auto engine = std::make_unique<StdEngine>();
    auto publisher = std::make_unique<MockEventPublisher>();
    auto* publisher_ptr = publisher.get();
    
    Store store(std::move(engine), std::move(publisher));
    
    store.set("mykey", std::make_unique<StringValue>("hello"));
    
    ASSERT_EQ(publisher_ptr->event_count(), 1);
    EXPECT_EQ(publisher_ptr->events()[0].key, "mykey");
    EXPECT_EQ(publisher_ptr->events()[0].event_type, "KeyChanged");
    EXPECT_EQ(publisher_ptr->events()[0].payload, "SET");
}

TEST(EventPublisherTest, DelPublishesKeyDeleted) {
    auto engine = std::make_unique<StdEngine>();
    auto publisher = std::make_unique<MockEventPublisher>();
    auto* publisher_ptr = publisher.get();
    
    Store store(std::move(engine), std::move(publisher));
    
    store.set("mykey", std::make_unique<StringValue>("hello"));
    publisher_ptr->clear();
    
    bool deleted = store.del("mykey");
    
    EXPECT_TRUE(deleted);
    ASSERT_EQ(publisher_ptr->event_count(), 1);
    EXPECT_EQ(publisher_ptr->events()[0].key, "mykey");
    EXPECT_EQ(publisher_ptr->events()[0].event_type, "KeyDeleted");
    EXPECT_EQ(publisher_ptr->events()[0].payload, "DEL");
}

TEST(EventPublisherTest, DelNonExistentKeyNoEvent) {
    auto engine = std::make_unique<StdEngine>();
    auto publisher = std::make_unique<MockEventPublisher>();
    auto* publisher_ptr = publisher.get();
    
    Store store(std::move(engine), std::move(publisher));
    
    bool deleted = store.del("nonexistent");
    
    EXPECT_FALSE(deleted);
    EXPECT_EQ(publisher_ptr->event_count(), 0);
}

TEST(EventPublisherTest, MultipleSetsPublishMultipleEvents) {
    auto engine = std::make_unique<StdEngine>();
    auto publisher = std::make_unique<MockEventPublisher>();
    auto* publisher_ptr = publisher.get();
    
    Store store(std::move(engine), std::move(publisher));
    
    store.set("key1", std::make_unique<StringValue>("val1"));
    store.set("key2", std::make_unique<StringValue>("val2"));
    store.set("key3", std::make_unique<StringValue>("val3"));
    
    EXPECT_EQ(publisher_ptr->event_count(), 3);
    EXPECT_EQ(publisher_ptr->events()[0].key, "key1");
    EXPECT_EQ(publisher_ptr->events()[1].key, "key2");
    EXPECT_EQ(publisher_ptr->events()[2].key, "key3");
}

TEST(EventPublisherTest, NullPublisherDoesNotCrash) {
    auto engine = std::make_unique<StdEngine>();
    
    Store store(std::move(engine), nullptr);
    
    store.set("mykey", std::make_unique<StringValue>("hello"));
    store.del("mykey");
    
    SUCCEED();
}

TEST(EventPublisherTest, ExpiredKeyPublishesKeyExpired) {
    auto engine = std::make_unique<StdEngine>();
    auto publisher = std::make_unique<MockEventPublisher>();
    auto* publisher_ptr = publisher.get();
    
    Store store(std::move(engine), std::move(publisher));
    
    store.set("temp_key", std::make_unique<StringValue>("temp"));
    publisher_ptr->clear();
    
    store.expire("temp_key", std::chrono::seconds(1));
    
    std::this_thread::sleep_for(std::chrono::seconds(2));

    auto result = store.get("temp_key");
    
    EXPECT_FALSE(result.has_value());
    ASSERT_EQ(publisher_ptr->event_count(), 1);
    EXPECT_EQ(publisher_ptr->events()[0].key, "temp_key");
    EXPECT_EQ(publisher_ptr->events()[0].event_type, "KeyExpired");
    EXPECT_EQ(publisher_ptr->events()[0].payload, "TTL");
}