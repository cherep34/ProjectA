#pragma once

#include "i_event_publisher.h"
#include <vector>
#include <string>

struct PublishedEvent {
    std::string key;
    std::string event_type;
    std::string payload;
};

class MockEventPublisher : public IEventPublisher {
private:
    std::vector<PublishedEvent> events_;
    
public:
    void publish(const std::string& key, 
                const std::string& event_type, 
                const std::string& payload) override {
        events_.push_back({key, event_type, payload});
    }
    
    const std::vector<PublishedEvent>& events() const {
        return events_;
    }
    
    void clear() {
        events_.clear();
    }
    
    std::size_t event_count() const {
        return events_.size();
    }
};