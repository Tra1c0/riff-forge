cmake_minimum_required(VERSION 4.2)

project(RiffForge VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static runtime: the app runs without a separately installed VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(cmake/Dependencies.cmake)

# ---------------------------------------------------------------------------
# riffcore: plain C++, no JUCE.
add_library(riffcore STATIC
    core/src/Version.cpp)

target_include_directories(riffcore PUBLIC core/include)
target_link_libraries(riffcore PUBLIC nlohmann_json::nlohmann_json)
target_compile_features(riffcore PUBLIC cxx_std_20)
if (MSVC)
    target_compile_options(riffcore PRIVATE /W4 /permissive- /utf-8)
endif()

# ---------------------------------------------------------------------------
# riffcli: console tool, no JUCE.
add_executable(riffcli tools/riffcli/Main.cpp)
target_link_libraries(riffcli PRIVATE riffcore)
if (MSVC)
    target_compile_options(riffcli PRIVATE /W4 /permissive- /utf-8)
endif()

# ---------------------------------------------------------------------------
# Tests
enable_testing()
include(${catch2_SOURCE_DIR}/extras/Catch.cmake)

add_executable(RiffCoreTests
    tests/core/SmokeTests.cpp)

target_compile_definitions(RiffCoreTests PRIVATE
    RIFF_PRESETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/presets"
    RIFF_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests")
target_link_libraries(RiffCoreTests PRIVATE riffcore Catch2::Catch2WithMain)
if (MSVC)
    target_compile_options(RiffCoreTests PRIVATE /W4 /permissive- /utf-8)
endif()
catch_discover_tests(RiffCoreTests DISCOVERY_MODE PRE_TEST)