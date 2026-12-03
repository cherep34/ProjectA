#pragma once

#include <iterator>
#include <string>
#include <vector>
#include <memory>

class StoreIterator {
private:
    std::shared_ptr<const std::vector<std::string>> keys_;
    std::size_t index_;
    
public:
    using iterator_category = std::forward_iterator_tag;
    using value_type = std::string;
    using difference_type = std::ptrdiff_t;
    using pointer = const std::string*;
    using reference = const std::string&;
    
    StoreIterator() : index_(0) {}
    
    StoreIterator(std::shared_ptr<const std::vector<std::string>> keys, std::size_t index) 
        : keys_(std::move(keys)), index_(index) {}
    
    reference operator*() const { 
        return (*keys_)[index_]; 
    }
    
    pointer operator->() const { 
        return &(*keys_)[index_]; 
    }
    
    StoreIterator& operator++() { 
        ++index_; 
        return *this; 
    }
    
    StoreIterator operator++(int) { 
        StoreIterator tmp = *this; 
        ++index_; 
        return tmp; 
    }
    
    bool operator==(const StoreIterator& other) const { 
        bool this_is_end = !keys_ || (keys_ && index_ >= keys_->size());
        bool other_is_end = !other.keys_ || (other.keys_ && other.index_ >= other.keys_->size());
        
        if (this_is_end && other_is_end) return true;
        if (this_is_end || other_is_end) return false;
        
        return index_ == other.index_ && keys_ == other.keys_;
    }
    
    bool operator!=(const StoreIterator& other) const { 
        return !(*this == other); 
    }
};

static_assert(std::forward_iterator<StoreIterator>, 
    "StoreIterator must satisfy forward_iterator concept");