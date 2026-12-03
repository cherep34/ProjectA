#pragma once

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

#include "iclock.h"
#include "i_event_publisher.h"
#include "istorage_engine.h"

// Фоновый сборщик истёкших ключей по TTL.
//
// Это пример шаблона "Active Object": поток владеет своим циклом обработки,
// внешние клиенты взаимодействуют с ним только через асинхронные сигналы
// (wake_up, request_stop). 
// Задача: вынести длительную или периодическую операцию (сборку TTL) в фоновый поток, не блокируя основной.
// Плата: сложность отладки, необходимость корректной синхронизации при остановке (graceful shutdown)
// и невозможность мгновенного получения результата.
class TtlReaper {
private:
    IStorageEngine& engine_;
    IEventPublisher* publisher_;
    IClock& clock_;
    std::chrono::milliseconds interval_;
    
    // ⚠️ КРИТИЧЕСКИ ВАЖНО: мьютекс и CV должны быть объявлены ПЕРЕД thread_!
    // Поля инициализируются в порядке объявления (сверху вниз).
    // std::jthread стартует сразу в конструкторе, и его лямбда обращается к wake_mutex_.
    // Если мьютекс объявлен после thread_, он ещё не инициализирован → Undefined Behavior.
    std::mutex wake_mutex_;
    std::condition_variable wake_cv_;
    std::jthread thread_;  // ← ОБЯЗАТЕЛЬНО ПОСЛЕДНИМ!
    
    void worker_loop(std::stop_token st) {
        while (!st.stop_requested()) {
            {
                std::unique_lock lock(wake_mutex_);
                wake_cv_.wait_for(lock, interval_, [&] {
                    return st.stop_requested();
                });
            }
            
            if (st.stop_requested()) break;
            
            auto now = clock_.now();
            auto expired = engine_.get_expired_keys(now);
            
            if (publisher_) {
                for (const auto& key : expired) {
                    publisher_->publish(key, "KeyExpired", "TTL");
                }
            }
        }
    }

public:
    TtlReaper(IStorageEngine& engine,
              IEventPublisher* publisher,
              IClock& clock,
              std::chrono::milliseconds interval = std::chrono::milliseconds(100))
        : engine_(engine)
        , publisher_(publisher)
        , clock_(clock)
        , interval_(interval)
        , thread_([this](std::stop_token st) { worker_loop(st); }) {
    }
    
    ~TtlReaper() {
        thread_.request_stop();
        wake_cv_.notify_all();
        // std::jthread автоматически выполнит join() в своём деструкторе
    }

    TtlReaper(const TtlReaper&) = delete;
    TtlReaper& operator=(const TtlReaper&) = delete;

    void wake_up() {
        wake_cv_.notify_all();
    }
};