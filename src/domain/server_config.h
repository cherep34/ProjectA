#pragma once

#include <string>
#include <cstdint>

struct ServerConfig {
    uint32_t max_connections{100};
    uint32_t timeout_ms{5000};
    uint32_t log_level{1};  // 0=off, 1=info, 2=debug
    std::string server_name{"kvs-default"};
    
    ServerConfig() = default;
    
    ServerConfig(uint32_t max_conn, uint32_t timeout, uint32_t log_lvl, std::string name)
        : max_connections(max_conn)
        , timeout_ms(timeout)
        , log_level(log_lvl)
        , server_name(std::move(name)) {}
};