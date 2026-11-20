#pragma once

#include <string>

// Интерфейс для публикации событий в брокер сообщений
class IEventPublisher {
public:
    virtual ~IEventPublisher() = default;
    virtual void publish(const std::string& key, 
                        const std::string& event_type, 
                        const std::string& payload) = 0;
};