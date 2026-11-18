#pragma once

#include "ilog_sink.h"
#include <memory>
#include <string>

class AppendOnlyLog {
private:
    std::unique_ptr<ILogSink> sink_;
    
public:
    explicit AppendOnlyLog(std::unique_ptr<ILogSink> sink)
        : sink_(std::move(sink)) {}
    
    static AppendOnlyLog create_file_log(const std::string& filename) {
        return AppendOnlyLog(std::make_unique<FileLogSink>(filename));
    }
    
    AppendOnlyLog(const AppendOnlyLog&) = delete;
    AppendOnlyLog& operator=(const AppendOnlyLog&) = delete;
    
    AppendOnlyLog(AppendOnlyLog&&) noexcept = default;
    AppendOnlyLog& operator=(AppendOnlyLog&&) noexcept = default;
    
    void log(const std::string& message) {
        if (sink_) {
            sink_->write(message);
        }
    }
    
    ILogSink* sink() const { return sink_.get(); }
};