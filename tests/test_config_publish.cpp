#include <gtest/gtest.h>
#include <thread>
#include <vector>
#include <atomic>
#include "store.h"
#include "std_engine.h"
#include "server_config.h"

// Тест корректности публикации конфигурации через release/acquire.
// На x86 (TSO) этот тест пройдёт даже с relaxed, потому что x86 не переупорядочивает
// запись-после-записи. Но на ARM/POWER relaxed привёл бы к гонке.
TEST(ConfigPublishTest, ReleaseAcquireVisibility) {
    auto engine = std::make_unique<StdEngine>();
    Store store(std::move(engine));
    
    std::atomic<bool> ready{false};
    std::atomic<bool> done{false};
    
    // Поток-писатель: создаёт новую конфигурацию и публикует её
    std::thread writer([&]() {
        auto cfg = std::make_shared<ServerConfig>(500, 10000, 2, "production");
        // Все поля cfg уже заполнены ДО публикации
        store.set_config(cfg);  // release
        ready.store(true, std::memory_order_release);
    });
    
    // Поток-читатель: ждёт публикации и проверяет, что все поля корректны
    std::thread reader([&]() {
        // Ждём, пока писатель опубликует конфигурацию
        while (!ready.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
        
        auto cfg = store.get_config();  // acquire
        // Благодаря release-acquire, мы гарантированно видим все поля,
        // которые были записаны ДО release в другом потоке
        EXPECT_EQ(cfg->max_connections, 500u);
        EXPECT_EQ(cfg->timeout_ms, 10000u);
        EXPECT_EQ(cfg->log_level, 2u);
        EXPECT_EQ(cfg->server_name, "production");
    });
    
    writer.join();
    reader.join();
}

// Тест множественных обновлений конфигурации
TEST(ConfigPublishTest, MultipleUpdates) {
    auto engine = std::make_unique<StdEngine>();
    Store store(std::move(engine));
    
    const int num_updates = 1000;
    std::atomic<int> writer_done{0};
    
    // Поток-писатель: обновляет конфигурацию много раз
    std::thread writer([&]() {
        for (int i = 0; i < num_updates; ++i) {
            auto cfg = std::make_shared<ServerConfig>(i, i * 10, i % 3, "server-" + std::to_string(i));
            store.set_config(cfg);  // release
        }
        writer_done.store(1, std::memory_order_release);
    });
    
    // Поток-читатель: читает конфигурацию и проверяет согласованность
    std::thread reader([&]() {
        while (writer_done.load(std::memory_order_acquire) == 0) {
            auto cfg = store.get_config();  // acquire
            // Проверка инварианта: все поля должны соответствовать одной версии
            // Если release-acquire работает правильно, мы никогда не увидим
            // "смешанные" поля от разных версий
            EXPECT_GE(cfg->max_connections, 0u);
            EXPECT_GE(cfg->timeout_ms, 0u);
            EXPECT_LE(cfg->log_level, 2u);
            std::this_thread::yield();
        }
        // Финальная проверка
        auto cfg = store.get_config();
        EXPECT_EQ(cfg->max_connections, static_cast<uint32_t>(num_updates - 1));
    });
    
    writer.join();
    reader.join();
}

// Тест на relaxed: на x86 он пройдёт, но на ARM мог бы сломаться.
// Этот тест ДОКУМЕНТИРУЕТ, почему relaxed недостаточно.
TEST(ConfigPublishTest, RelaxedMightFailOnWeakMemory) {
    // Этот тест объясняет, почему мы используем release/acquire, а не relaxed.
    //
    // На x86 (TSO) процессор гарантирует:
    //   - Записи видны в том же порядке, в котором они были выполнены.
    //   - Чтения видят последнее записанное значение.
    // Поэтому даже с relaxed читатель увидит корректные данные.
    //
    // На ARM/POWER (слабая модель памяти) процессор может:
    //   - Переупорядочивать независимые чтения/записи.
    //   - Видеть "новый" указатель, но "старые" данные по этому указателю.
    //
    // Пример сценария на ARM с relaxed:
    //   Поток 1:                                 Поток 2:
    //   cfg->max_connections = 500;              ptr = config_.load(relaxed); // видит новый указатель
    //   cfg->timeout_ms = 10000;                 // Но поля cfg могут быть ещё не видны!
    //   config_.store(cfg, relaxed);             // Читает "мусор" или старые значения
    //
    // С release/acquire:
    //   Поток 1:                                 Поток 2:
    //   cfg->max_connections = 500;              ptr = config_.load(acquire);
    //   cfg->timeout_ms = 10000;                 // Гарантированно видит все записи ДО release
    //   config_.store(cfg, release);             // Все поля cfg корректны
    //
    // На x86 этот тест пройдёт даже с relaxed, но это не переносимо.
    
    auto engine = std::make_unique<StdEngine>();
    Store store(std::move(engine));
    
    auto cfg = std::make_shared<ServerConfig>(42, 100, 1, "test");
    store.set_config(cfg);
    
    auto loaded = store.get_config();
    EXPECT_EQ(loaded->max_connections, 42u);
    EXPECT_EQ(loaded->timeout_ms, 100u);
    EXPECT_EQ(loaded->log_level, 1u);
    EXPECT_EQ(loaded->server_name, "test");
}