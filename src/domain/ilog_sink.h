#pragma once

#include <string>
#include <fstream>
#include <vector>
#include <memory>


class ILogSink {
public:
    virtual ~ILogSink() = default;
    virtual void write(const std::string& entry) = 0;
};

class FileLogSink : public ILogSink {
private:
    std::ofstream file_;
    std::string filename_;
    
public:
    explicit FileLogSink(const std::string& filename) 
        : filename_(filename) {
        file_.open(filename, std::ios::app);
        if (!file_.is_open()) {
            throw std::runtime_error("Failed to open log file: " + filename);
        }
    }
    
    ~FileLogSink() override {
        if (file_.is_open()) {
            file_.flush();
            file_.close();
        }
    }
    
    FileLogSink(const FileLogSink&) = delete;
    FileLogSink& operator=(const FileLogSink&) = delete;
    
    FileLogSink(FileLogSink&& other) noexcept
        : file_(std::move(other.file_))
        , filename_(std::move(other.filename_)) {}
    
    FileLogSink& operator=(FileLogSink&& other) noexcept {
        if (this != &other) {
            if (file_.is_open()) {
                file_.flush();
                file_.close();
            }
            file_ = std::move(other.file_);
            filename_ = std::move(other.filename_);
        }
        return *this;
    }
    
    void write(const std::string& entry) override {
        if (file_.is_open()) {
            file_ << entry << "\n";
            file_.flush();
        }
    }
    
    const std::string& filename() const { return filename_; }
};

class MemoryLogSink : public ILogSink {
private:
    std::vector<std::string> entries_;
    
public:
    void write(const std::string& entry) override {
        entries_.push_back(entry);
    }
    
    const std::vector<std::string>& entries() const {
        return entries_;
    }
    
    std::size_t size() const {
        return entries_.size();
    }
    
    void clear() {
        entries_.clear();
    }
};

class NullLogSink : public ILogSink {
public:
    void write(const std::string&) override {
    }
};