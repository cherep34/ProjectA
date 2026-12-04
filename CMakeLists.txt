cmake_minimum_required(VERSION 3.20)
project(KVS_Project LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra -Wshadow)

# ==============================================================================
# СЛОЙ 1: DOMAIN (Ядро)
# Зависимости: ТОЛЬКО стандартная библиотека C++
# ==============================================================================
add_library(kvs_domain STATIC
    src/domain/value.cpp
)
target_include_directories(kvs_domain PUBLIC ${CMAKE_SOURCE_DIR}/src/domain)


# ==============================================================================
# СЛОЙ 2: APPLICATION (Сценарии)
# Зависимости: domain
# ==============================================================================
add_library(kvs_application STATIC
    src/application/store.cpp
    src/application/parser.cpp
)
target_include_directories(kvs_application PUBLIC 
    ${CMAKE_SOURCE_DIR}/src/application
    ${CMAKE_SOURCE_DIR}/src/domain
)
target_link_libraries(kvs_application PUBLIC kvs_domain)


# ==============================================================================
# СЛОЙ 3: INFRASTRUCTURE (Реализации)
# Зависимости: application, domain
# ==============================================================================
add_library(kvs_infrastructure STATIC
    src/infrastructure/owning_buffer.cpp
    src/infrastructure/shard.cpp
)
target_include_directories(kvs_infrastructure PUBLIC 
    ${CMAKE_SOURCE_DIR}/src/infrastructure
    ${CMAKE_SOURCE_DIR}/src/application
    ${CMAKE_SOURCE_DIR}/src/domain
)
target_link_libraries(kvs_infrastructure PUBLIC kvs_application)


# ==============================================================================
# ВНЕШНИЕ ЗАВИСИМОСТИ
# ==============================================================================
find_package(lab_kafka REQUIRED)

include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.14.0
)
FetchContent_MakeAvailable(googletest)
enable_testing()


# ==============================================================================
# ИСПОЛНЯЕМЫЕ ФАЙЛЫ
# ==============================================================================

# 1. Основной сервер (знает о Kafka, так как это Composition Root)
add_executable(kvs_cli src/main.cpp)
target_link_libraries(kvs_cli PRIVATE kvs_infrastructure lab::kafka)

# 2. Consumer для просмотра событий (знает только о Kafka)
add_executable(kvs_tail src/kvs_tail.cpp)
target_link_libraries(kvs_tail PRIVATE lab::kafka)


# ==============================================================================
# ТЕСТЫ
# ВАЖНО: Не линкуются с lab::kafka, используют MockEventPublisher
# ==============================================================================
add_executable(kvs_tests
    tests/test_owning_buffer.cpp
    tests/test_append_only_log.cpp
    tests/test_file_deleter.cpp
    tests/test_serializable.cpp
    tests/test_key_like.cpp
    tests/test_keys.cpp
    tests/test_projection.cpp
    tests/test_record_version.cpp
    tests/test_dangling_range.cpp
    tests/test_function_traits.cpp
    tests/test_command_registry.cpp
    tests/test_convert_comparison.cpp
    tests/test_handlers.cpp
    tests/test_list_value.cpp
    tests/test_store_iterator.cpp
    tests/test_keys_range.cpp
    tests/test_algorithms.cpp
    tests/test_iclock.cpp
    tests/test_event_publisher.cpp
    tests/test_mset_deadlock.cpp
    tests/test_thread_pool.cpp
    tests/test_ttl_reaper.cpp
    tests/test_compact.cpp
    tests/test_mset_deadlock_naive.cpp
    tests/test_metrics.cpp
    tests/test_config_publish.cpp
    tests/test_spinlock.cpp
    tests/test_lock_free_stack.cpp
    tests/test_aba_problem.cpp
)
target_include_directories(kvs_tests PRIVATE 
    ${CMAKE_SOURCE_DIR}/src/domain
    ${CMAKE_SOURCE_DIR}/src/application
    ${CMAKE_SOURCE_DIR}/src/infrastructure
)
target_link_libraries(kvs_tests PRIVATE kvs_infrastructure GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(kvs_tests)


# ==============================================================================
# БЕНЧМАРКИ
# ==============================================================================
add_executable(list_benchmark benchmarks/list_benchmark.cpp)
target_compile_options(list_benchmark PRIVATE -O3)
target_include_directories(list_benchmark PRIVATE ${CMAKE_SOURCE_DIR}/src/domain ${CMAKE_SOURCE_DIR}/src/application)

add_executable(map_benchmark benchmarks/map_benchmark.cpp)
target_compile_options(map_benchmark PRIVATE -O3)
target_include_directories(map_benchmark PRIVATE ${CMAKE_SOURCE_DIR}/src/domain ${CMAKE_SOURCE_DIR}/src/application)

add_executable(emplace_benchmark benchmarks/emplace_benchmark.cpp)
target_compile_options(emplace_benchmark PRIVATE -O3)
target_include_directories(emplace_benchmark PRIVATE ${CMAKE_SOURCE_DIR}/src/domain ${CMAKE_SOURCE_DIR}/src/application)

add_executable(hash_benchmark benchmarks/hash_benchmark.cpp)
target_compile_options(hash_benchmark PRIVATE -O3)
target_include_directories(hash_benchmark PRIVATE ${CMAKE_SOURCE_DIR}/src/infrastructure ${CMAKE_SOURCE_DIR}/src/domain)

add_executable(engine_benchmark benchmarks/engine_benchmark.cpp)
target_compile_options(engine_benchmark PRIVATE -O3)
target_include_directories(engine_benchmark PRIVATE ${CMAKE_SOURCE_DIR}/src/infrastructure ${CMAKE_SOURCE_DIR}/src/domain)
target_link_libraries(engine_benchmark PRIVATE kvs_infrastructure)

add_executable(shard_benchmark benchmarks/shard_benchmark.cpp)
target_compile_options(shard_benchmark PRIVATE -O3)
target_include_directories(shard_benchmark PRIVATE 
    ${CMAKE_SOURCE_DIR}/src/infrastructure 
    ${CMAKE_SOURCE_DIR}/src/domain
)
target_link_libraries(shard_benchmark PRIVATE kvs_infrastructure)