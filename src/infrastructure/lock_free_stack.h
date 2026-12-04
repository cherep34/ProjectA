#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>

// Lock-free стек (стек Трайбера) с защитой от ABA через tagged pointer.

// Tagged pointer: объединяем указатель и счётчик версий в одно 64-битное значение.
// Нижние 48 бит — указатель (на x86_64 используется только 48 бит виртуальной памяти).
// Верхние 16 бит — счётчик версий (65536 уникальных значений, затем переполнение).

// Почему это НЕ полноценная защита от всех проблем с памятью:
//   - Tagged pointer защищает от ABA, но НЕ от use-after-free, если память освобождается.
//   - Полноценная защита требует hazard pointers или epoch-based reclamation (RCU).
//   - В рамках учебного проекта мы НЕ освобождаем память узлов в течение жизни стека
//     (кроме деструктора), что делает tagged pointer достаточным.
//   - В эксплуатации это грозит утечкой памяти при длительной работе стека.
template <typename T>
class LockFreeStack {
private:
    struct Node {
        T value;
        Node* next;
        
        explicit Node(T val) : value(std::move(val)), next(nullptr) {}
    };
    
    struct TaggedPtr {
        uint64_t packed;
        
        TaggedPtr() : packed(0) {}
        TaggedPtr(Node* p, uint16_t v) {
            uint64_t ptr_val = reinterpret_cast<uint64_t>(p);
            // x86_64 использует 48 бит для адресов, верхние 16 бит равны 0
            packed = (static_cast<uint64_t>(v) << 48) | (ptr_val & 0x0000FFFFFFFFFFFFULL);
        }
        
        Node* get_ptr() const {
            return reinterpret_cast<Node*>(packed & 0x0000FFFFFFFFFFFFULL);
        }
        
        uint16_t get_version() const {
            return static_cast<uint16_t>(packed >> 48);
        }
        
        bool operator==(const TaggedPtr& other) const {
            return packed == other.packed;
        }
    };
    
    static_assert(sizeof(TaggedPtr) == sizeof(uint64_t), "TaggedPtr must be 64 bits");
    
    std::atomic<uint64_t> top_{0};
    
    TaggedPtr get_top() const {
        TaggedPtr tp;
        tp.packed = top_.load(std::memory_order_relaxed);
        return tp;
    }
    
    bool cas_top(TaggedPtr& expected, TaggedPtr desired) {
        uint64_t expected_raw = expected.packed;
        uint64_t desired_raw = desired.packed;
        bool success = top_.compare_exchange_weak(expected_raw, desired_raw,
            std::memory_order_acq_rel,
            std::memory_order_relaxed);
        // При неудаче CAS, expected_raw обновляется текущим значением top_
        expected.packed = expected_raw;
        return success;
    }
    
public:
    LockFreeStack() = default;
    
    ~LockFreeStack() {
        TaggedPtr current = get_top();
        while (current.get_ptr() != nullptr) {
            Node* next = current.get_ptr()->next;
            delete current.get_ptr();
            current = TaggedPtr(next, 0);
        }
    }
    
    LockFreeStack(const LockFreeStack&) = delete;
    LockFreeStack& operator=(const LockFreeStack&) = delete;
    
    void push(T value) {
        // Разбор CAS:
        //   - expected = old_top (текущая вершина).
        //   - desired = new_top (новый узел + увеличенная версия).
        //   - Если top_ == expected: атомарно заменяем на desired, успех.
        //   - Если top_ != expected: CAS возвращает false, expected обновляется
        //     до текущего значения top_. Повторяем попытку.
        //   - Почему weak, а не strong? weak может spuriously fail,
        //     но на ARM weak быстрее, так как не требует внутреннего retry.
        Node* new_node = new Node(std::move(value));
        TaggedPtr old_top = get_top();
        
        do {
            new_node->next = old_top.get_ptr();
            TaggedPtr new_top(new_node, old_top.get_version() + 1);
            
            if (cas_top(old_top, new_top)) {
                return;  // успех
            }
            // если CAS не удался, old_top.packed уже обновлён внутри cas_top
            // new_node->next будет перезаписан в следующей итерации
        } while (true);
    }
    
    std::optional<T> pop() {
        // Разбор CAS:
        //   - expected = old_top, desired = next_node + новая версия.
        //   - При успехе: top_ = next_node, извлекаем значение.
        //   - При неудаче: old_top обновляется, повторяем попытку.
        TaggedPtr old_top = get_top();
        
        while (old_top.get_ptr() != nullptr) {
            Node* next_node = old_top.get_ptr()->next;
            TaggedPtr new_top(next_node, old_top.get_version() + 1);
            
            if (cas_top(old_top, new_top)) {
                T value = std::move(old_top.get_ptr()->value);
                // ВАЖНО: НЕ освобождаем память здесь!
                // В реальной системе нужен hazard pointer или epoch-based reclamation.
                // Для учебного проекта мы оставляем узлы в памяти (утечка).
                // В деструкторе всё освободится.
                return value;
            }
            // если CAS не удался, old_top обновлён
        }
        
        return std::nullopt;
    }
    
    bool empty() const {
        return get_top().get_ptr() == nullptr;
    }
};