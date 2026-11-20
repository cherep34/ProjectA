#pragma once

#include "i_event_publisher.h"
#include "lab/kafka/event_bus.hpp"
#include <string>
#include <memory>
#include <iostream>

class KafkaEventPublisher : public IEventPublisher {
private:
    lab::kafka::Producer producer_;
    
public:
    explicit KafkaEventPublisher(const std::string& topic = "kvs.events")
        : producer_(lab::kafka::ProducerOptions{
              .topic = topic,
              .brokers = "localhost:9092",
              .client_id = "kvs-server"
          }) {
        
        producer_.on_delivery([](const lab::kafka::DeliveryReport& report) {
            if (!report.ok) {
                std::cerr << "[kafka] Delivery failed for key '" << report.key 
                          << "': " << report.error << "\n";
            }
        });
    }
    
    void publish(const std::string& key, 
                const std::string& event_type, 
                const std::string& payload) override {
        
        std::string body = event_type + "\t" + payload;
        
        try {
            producer_.send(key, body);
        } catch (const lab::kafka::Error& e) {
            std::cerr << "[kafka] Queue full or error: " << e.what() << "\n";
        }
    }
};