cmake_minimum_required(VERSION 3.20)
project(xclone_dsa_engine LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /utf-8 /EHsc)
    add_compile_definitions(_WIN32_WINNT=0x0A00 WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

include(FetchContent)

# 1. Standalone Asio (required by Crow)
FetchContent_Declare(
    asio
    URL https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-1-30-2.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(asio)

add_library(asio_headers INTERFACE)
target_include_directories(asio_headers INTERFACE "${asio_SOURCE_DIR}/asio/include")
target_compile_definitions(asio_headers INTERFACE ASIO_STANDALONE)

# 2. Crow C++ microframework (v1.2.0)
set(ASIO_INCLUDE_DIR "${asio_SOURCE_DIR}/asio/include" CACHE PATH "" FORCE)
set(CROW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CROW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CROW_ENABLE_COMPRESSION OFF CACHE BOOL "" FORCE)
set(CROW_ENABLE_SSL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    Crow
    URL https://github.com/CrowCpp/Crow/archive/refs/tags/v1.2.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(Crow)

# 3. SQLite3 Amalgamation (3.46.1)
FetchContent_Declare(
    sqlite3_amalgamation
    URL https://www.sqlite.org/2024/sqlite-amalgamation-3460100.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(sqlite3_amalgamation)

add_library(sqlite3 STATIC
    "${sqlite3_amalgamation_SOURCE_DIR}/sqlite3.c"
)
target_include_directories(sqlite3 PUBLIC "${sqlite3_amalgamation_SOURCE_DIR}")

# 4. Argon2id (phc-winner-argon2 20190702)
FetchContent_Declare(
    argon2_ref
    URL https://github.com/P-H-C/phc-winner-argon2/archive/refs/tags/20190702.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(argon2_ref)

add_library(argon2 STATIC
    "${argon2_ref_SOURCE_DIR}/src/argon2.c"
    "${argon2_ref_SOURCE_DIR}/src/core.c"
    "${argon2_ref_SOURCE_DIR}/src/blake2/blake2b.c"
    "${argon2_ref_SOURCE_DIR}/src/thread.c"
    "${argon2_ref_SOURCE_DIR}/src/encoding.c"
    "${argon2_ref_SOURCE_DIR}/src/ref.c"
)
target_include_directories(argon2 PUBLIC "${argon2_ref_SOURCE_DIR}/include")
if(MSVC)
    target_compile_options(argon2 PRIVATE /W0)
endif()

# Core Phase 2 DSA Engine library (preserved)
add_library(xclone_engine STATIC
    src/twitter_engine.cpp
)
target_include_directories(xclone_engine PUBLIC include)

# Phase 3 Backend library (SQLite + Argon2id/BCrypt + WebSocket Hub + REST Routes)
add_library(xclone_backend_lib STATIC
    src/database/sqlite_db.cpp
    src/security/crypto_service.cpp
    src/realtime/ws_hub.cpp
    src/realtime/discovery_responder.cpp
    src/api/routes.cpp
)
target_include_directories(xclone_backend_lib PUBLIC include)
target_link_libraries(xclone_backend_lib PUBLIC
    xclone_engine
    sqlite3
    argon2
    Crow::Crow
    asio_headers
)
if(WIN32)
    target_link_libraries(xclone_backend_lib PUBLIC bcrypt ws2_32 mswsock)
endif()

# Phase 3 Server Executable
add_executable(xclone_server
    src/main.cpp
)
target_link_libraries(xclone_server PRIVATE xclone_backend_lib)

# Tests (Phase 2 + Phase 3)
enable_testing()

add_executable(test_structures tests/test_structures.cpp)
target_include_directories(test_structures PRIVATE include)
add_test(NAME UnitStructuresTests COMMAND test_structures)

add_executable(test_algorithms tests/test_algorithms.cpp)
target_include_directories(test_algorithms PRIVATE include)
add_test(NAME UnitAlgorithmsTests COMMAND test_algorithms)

add_executable(test_engine_e2e tests/test_engine_e2e.cpp)
target_link_libraries(test_engine_e2e PRIVATE xclone_engine)
add_test(NAME EngineE2ETests COMMAND test_engine_e2e)

add_executable(test_phase3_integration tests/test_phase3_integration.cpp)
target_link_libraries(test_phase3_integration PRIVATE xclone_backend_lib)
add_test(NAME Phase3IntegrationTests COMMAND test_phase3_integration)

add_executable(benchmark_suite benchmarks/benchmark_suite.cpp)
target_include_directories(benchmark_suite PRIVATE include)
