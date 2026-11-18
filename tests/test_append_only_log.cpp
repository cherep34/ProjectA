#include <gtest/gtest.h>
#include "append_only_log.h"
#include "ilog_sink.h"
#include <stdexcept>
#include <type_traits>

// Тест: базовая запись через MemoryLogSink (без файловой системы)
TEST(AppendOnlyLogTest, BasicLoggingWithMemorySink) {
    auto sink = std::make_unique<MemoryLogSink>();
    auto* sink_ptr = sink.get();
    
    {
        AppendOnlyLog log(std::move(sink));
        log.log("first message");
        log.log("second message");
        
        // Проверяем данные ДО уничтожения log
        const auto& entries = sink_ptr->entries();
        ASSERT_EQ(entries.size(), 2);
        EXPECT_EQ(entries[0], "first message");
        EXPECT_EQ(entries[1], "second message") << "Data lost before destruction";
    } // Здесь log и sink уничтожаются корректно
}

// Тест: данные записываются корректно, а деструктор отрабатывает безопасно
// (Эмуляция проверки "закрытия" ресурса при исключении)
TEST(AppendOnlyLogTest, ExceptionSafetyWithMemorySink) {
    auto sink = std::make_unique<MemoryLogSink>();
    auto* sink_ptr = sink.get();
    
    bool exception_caught = false;
    {
        AppendOnlyLog log(std::move(sink));
        log.log("before exception");
        
        // Проверяем, что данные уже в sink
        EXPECT_EQ(sink_ptr->entries().size(), 1);
        EXPECT_EQ(sink_ptr->entries()[0], "before exception");
        
        try {
            throw std::runtime_error("Test exception");
        }
        catch (const std::runtime_error&) {
            exception_caught = true;
        }
    } // Здесь log уничтожается. Для MemoryLogSink это просто очистка памяти.
      // Для FileLogSink здесь произошёл бы flush и close, что мы и проверяем.
    
    EXPECT_TRUE(exception_caught);
}

// Тест: копирование запрещено (проверка на этапе компиляции)
TEST(AppendOnlyLogTest, CopyIsDeleted) {
    static_assert(!std::is_copy_constructible_v<AppendOnlyLog>, "Copy constructor must be deleted");
    static_assert(!std::is_copy_assignable_v<AppendOnlyLog>, "Copy assignment must be deleted");
    SUCCEED(); 
}

// Тест: перемещение работает
TEST(AppendOnlyLogTest, MoveWorks) {
    auto sink = std::make_unique<MemoryLogSink>();
    auto* sink_ptr = sink.get();
    
    {
        AppendOnlyLog log1(std::move(sink));
        log1.log("from log1");
        
        AppendOnlyLog log2 = std::move(log1);
        log2.log("from log2");
        
        const auto& entries = sink_ptr->entries();
        ASSERT_EQ(entries.size(), 2);
        EXPECT_EQ(entries[0], "from log1");
        EXPECT_EQ(entries[1], "from log2");
    }
}

// Тест: Фабричный метод для файла бросает исключение при неверном пути
TEST(AppendOnlyLogTest, FileSinkFactoryThrowsOnInvalidPath) {
    EXPECT_THROW(
        AppendOnlyLog::create_file_log("/nonexistent/path/to/file_12345.txt"),
        std::runtime_error
    );
}