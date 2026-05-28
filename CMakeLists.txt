cmake_minimum_required(VERSION 3.14)
project(taskqueue)

set(CMAKE_CXX_STANDARD 20)

include_directories(
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/taskqueue/src/core"
    "${CMAKE_CURRENT_SOURCE_DIR}/taskqueue/src/handlers"
    "${CMAKE_CURRENT_SOURCE_DIR}/taskqueue/src/utils"
)

# ── LSM-Store library (no main) for linking into tests ─────────────
add_library(lsm-lib STATIC
    "lsm-store/src/BloomFilter.cpp"
    "lsm-store/src/Compactor.cpp"
    "lsm-store/src/LSMStore.cpp"
    "lsm-store/src/MemTable.cpp"
    "lsm-store/src/SSTableReader.cpp"
    "lsm-store/src/SSTableWriter.cpp"
    "lsm-store/src/WAL.cpp")
target_include_directories(lsm-lib PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/lsm-store/src"
)

# ── Main daemon executable ──────────────────────────────────────────
add_executable(taskqueue
    "taskqueue.cpp"
    "taskqueue/src/core/Queue.cpp"
    "taskqueue/src/core/Dispatcher.cpp"
    "taskqueue/src/core/ThreadPool.cpp"
    "taskqueue/src/core/TcpServer.cpp"
    "taskqueue/src/handlers/DummyHandler.cpp"
    "taskqueue/src/utils/Utils.cpp"
    "taskqueue/src/utils/Logger.cpp"
    "taskqueue/src/utils/Config.cpp")

target_link_libraries(taskqueue ws2_32 daemon-lib lsm-lib)

# ── Google Test ─────────────────────────────────────────────────────
include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)
enable_testing()

# Shared library of all daemon sources (no main) for linking into tests
add_library(daemon-lib STATIC
    "taskqueue/src/core/Queue.cpp"
    "taskqueue/src/core/Dispatcher.cpp"
    "taskqueue/src/core/ThreadPool.cpp"
    "taskqueue/src/core/TcpServer.cpp"
    "taskqueue/src/handlers/DummyHandler.cpp"
    "taskqueue/src/utils/Utils.cpp"
    "taskqueue/src/utils/Logger.cpp"
    "taskqueue/src/utils/Config.cpp"
    "taskqueue/src/core/LSMStorage.h" "taskqueue/src/core/LSMStorage.cpp")
target_link_libraries(daemon-lib ws2_32 lsm-lib)

# ── Test executable ─────────────────────────────────────────────────
add_executable(taskqueue-tests
    "taskqueue/tests/TestQueue.cpp"
    "taskqueue/tests/TestDispatcher.cpp"
    "taskqueue/tests/TestLSMStorage.cpp"
    "taskqueue/tests/TestLSMStorageIntegration.cpp")

target_link_libraries(taskqueue-tests
    daemon-lib
    lsm-lib
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(taskqueue-tests)

# ── LSM-Store test executable ───────────────────────────────────────
add_executable(lsm-store-tests
    "lsm-store/tests/TestMemTable.cpp"
    "lsm-store/tests/TestSSTable.cpp"
    "lsm-store/tests/TestCompactor.cpp"
    "lsm-store/tests/TestLSMStore.cpp")
target_link_libraries(lsm-store-tests
    lsm-lib
    GTest::gtest_main
)
gtest_discover_tests(lsm-store-tests)