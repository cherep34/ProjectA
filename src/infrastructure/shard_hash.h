#pragma once

#include <string>
#include <cstddef>

inline std::size_t shard_hash(const std::string& key, std::size_t num_shards) {
    std::size_t hash = 1469598103934665603ULL;
    for (char c : key) {
        hash ^= static_cast<std::size_t>(c);
        hash *= 1099511628211ULL;
    }
    return hash % num_shards;
}