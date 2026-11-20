#include <iostream>
#include <string>
#include <atomic>
#include <csignal>
#include "lab/kafka/event_bus.hpp"

std::atomic<bool> running{true};

void signal_handler(int) {
    running = false;
}

int main() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);
    
    std::cout << "KVS Tail - listening for events on topic 'kvs.events'\n";
    std::cout << "Press Ctrl+C to stop\n\n";
    
    try {
        lab::kafka::Consumer consumer(lab::kafka::ConsumerOptions{
            .topic = "kvs.events",
            .group_id = "kvs-tail",
            .from_beginning = false, 
            .auto_commit = true
        });
        
        std::cout << "Consumer started. Waiting for events...\n\n";
        
        while (running) {
            auto records = consumer.poll(std::chrono::milliseconds(500));
            
            for (const auto& record : records) {
                std::cout << "[P" << record.partition << ":O" << record.offset << "] "
                          << record.key << " -> " << record.value << "\n";
            }
        }
        
        std::cout << "\nShutting down...\n";
    } catch (const lab::kafka::Error& e) {
        std::cerr << "Kafka error: " << e.what() << "\n";
        return 1;
    }
    
    return 0;
}