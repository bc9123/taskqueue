cmake_minimum_required(VERSION 3.14)
project(taskqueue)

set(CMAKE_CXX_STANDARD 20)

include_directories(
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/taskqueue/src/core"
    "${CMAKE_CURRENT_SOURCE_DIR}/taskqueue/src/handlers"
    "${CMAKE_CURRENT_SOURCE_DIR}/taskqueue/src/utils"
)

# ── Main daemon executable ──────────────────────────────────────────
add_executable(taskqueue
    "taskqueue.cpp"
    "sqlite3.c"
    "taskqueue/src/core/Queue.cpp"
    "taskqueue/src/core/Dispatcher.cpp"
    "taskqueue/src/core/ThreadPool.cpp"
    "taskqueue/src/core/SqliteStorage.cpp"
    "taskqueue/src/core/TcpServer.cpp"
    "taskqueue/src/handlers/DummyHandler.cpp"
    "taskqueue/src/utils/Utils.cpp"
    "taskqueue/src/utils/Logger.cpp"
    "taskqueue/src/utils/Config.cpp"
)

target_link_libraries(taskqueue ws2_32)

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
    "sqlite3.c"
    "taskqueue/src/core/Queue.cpp"
    "taskqueue/src/core/Dispatcher.cpp"
    "taskqueue/src/core/ThreadPool.cpp"
    "taskqueue/src/core/SqliteStorage.cpp"
    "taskqueue/src/core/TcpServer.cpp"
    "taskqueue/src/handlers/DummyHandler.cpp"
    "taskqueue/src/utils/Utils.cpp"
    "taskqueue/src/utils/Logger.cpp"
    "taskqueue/src/utils/Config.cpp"
)
target_link_libraries(daemon-lib ws2_32)

# ── Test executable ─────────────────────────────────────────────────
add_executable(taskqueue-tests
    "taskqueue/tests/TestQueue.cpp"
    "taskqueue/tests/TestDispatcher.cpp"
    "taskqueue/tests/TestSqliteStorage.cpp"
    "taskqueue/tests/TestIntegration.cpp"
)

target_link_libraries(taskqueue-tests
    daemon-lib
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(taskqueue-tests)