#pragma once

#include <atomic>
#include <thread>

// Спин-блокировка на std::atomic_flag.
//
// std::atomic_flag — это самый низкоуровневый атомарный примитив в C++.
// Он гарантированно lock-free (в отличие от std::atomic<bool>, который
// теоретически может быть реализован через мьютекс).
//
// Почему memory_order_acquire/release, а не relaxed?
//   - relaxed гарантирует только атомарность самого флага.
//   - Но нам нужна happens-before связь: всё, что было записано в критической
//     секции ДО unlock(), должно быть видно потоку, который захватил блокировку ПОСЛЕ.
//   - Без acquire/release компилятор и процессор могли бы переупорядочить
//     операции внутри критической секции наружу, что сломало бы семантику мьютекса.
//
// Почему не seq_cst?
//   - seq_cst даёт глобальный порядок всех seq_cst-операций во всей программе.
//   - Для изолированной блокировки это избыточно: нам нужна синхронизация
//     только между владельцем и следующим владельцем, а не со всеми потоками.
//   - acquire/release достаточно и быстрее на ARM/POWER.
//
// Когда уместна спин-блокировка:
//   1. Критическая секция очень короткая (несколько инструкций, < 1 мкс).
//   2. Низкая конкуренция (1-2 потока одновременно пытаются захватить).
//   3. Нужна минимальная латентность (реал-тайм, high-frequency trading).
//
// Когда НЕ уместна:
//   1. Критическая секция длинная (I/O, аллокации, syscall).
//   2. Высокая конкуренция (много потоков).
//   3. Одноядерные системы (спинящий поток не даёт работать владельцу).
class SpinLock {
private:
    std::atomic_flag flag_ = ATOMIC_FLAG_INIT;
    
public:
    SpinLock() = default;

    SpinLock(const SpinLock&) = delete;
    SpinLock& operator=(const SpinLock&) = delete;
    
    void lock() noexcept {
        // memory_order_acquire: гарантирует, что все последующие чтения/записи
        // (внутри критической секции) не будут перемещены НАЗАД перед захватом блокировки.
        while (flag_.test_and_set(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
    }
    
    void unlock() noexcept {
        // memory_order_release: гарантирует, что все предыдущие чтения/записи
        // (внутри критической секции) не будут перемещены ВПЕРЁД после освобождения.
        flag_.clear(std::memory_order_release);
    }

    bool try_lock() noexcept {
        return !flag_.test_and_set(std::memory_order_acquire);
    }
};


class SpinLockGuard {
private:
    SpinLock& lock_;
    
public:
    explicit SpinLockGuard(SpinLock& lock) : lock_(lock) {
        lock_.lock();
    }
    
    ~SpinLockGuard() {
        lock_.unlock();
    }
    
    SpinLockGuard(const SpinLockGuard&) = delete;
    SpinLockGuard& operator=(const SpinLockGuard&) = delete;
};