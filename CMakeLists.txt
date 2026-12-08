cmake_minimum_required(VERSION 3.25)
if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
endif()
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "Embedded")
project(kestrel VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(KESTREL_STATS "Enable search/TT diagnostic statistics (for dev/debug builds)" OFF)
option(KESTREL_BUILD_TESTS "Build Kestrel unit and perft test suite" ON)

set(ENGINE_CORE_SOURCES
    src/bitboard.cpp
    src/zobrist.cpp
    src/position.cpp
    src/movegen.cpp
    src/perft.cpp
    src/eval.cpp
    src/tt.cpp
    src/search.cpp
    src/uci.cpp
)

add_library(kestrel_core STATIC ${ENGINE_CORE_SOURCES})
target_include_directories(kestrel_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

if(MSVC)
    target_compile_options(kestrel_core PRIVATE
        /W4
        /permissive-
        $<$<CONFIG:Release>:/Oi /Ot /GL>
    )
    target_link_options(kestrel_core PUBLIC
        $<$<CONFIG:Release>:/LTCG>
    )
else()
    target_compile_options(kestrel_core PRIVATE
        -Wall -Wextra -Wpedantic
        $<$<CONFIG:Release>:-O3 -march=native -flto>
    )
endif()

if(KESTREL_STATS)
    target_compile_definitions(kestrel_core PUBLIC KESTREL_STATS=1)
endif()

add_executable(kestrel src/main.cpp)
target_link_libraries(kestrel PRIVATE kestrel_core)

if(KESTREL_BUILD_TESTS)
    enable_testing()
    add_executable(kestrel_tests tests/test_main.cpp)
    target_link_libraries(kestrel_tests PRIVATE kestrel_core)
    add_test(NAME kestrel_unit_and_perft COMMAND kestrel_tests)
endif()
