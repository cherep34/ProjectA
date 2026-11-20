#!/bin/bash
# Если CMakeLists.txt изменился или build/ нет — полная пересборка
# Иначе — инкрементальная (быстрая)

if [ ! -d build ] || [ CMakeLists.txt -nt build/CMakeCache.txt ]; then
    echo "=== Полная конфигурация ==="
    cmake -B build -GNinja
fi

echo "=== Сборка ==="
ninja -C build

echo "=== Запуск ==="
./build/kvs_cli