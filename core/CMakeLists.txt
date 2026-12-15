# Game rules in plain C++20: no Qt, no UI. Built by the Qt app, and later by
# the Apple apps. Also builds on its own: cmake -S core -B build-core
cmake_minimum_required(VERSION 3.21)

project(cbcg_core VERSION 0.1 LANGUAGES CXX)

add_library(cbcg_core STATIC
    include/cbcg/cards.h
    include/cbcg/game.h
    include/cbcg/bot.h
    include/cbcg/protocol.h
    src/income.h
    src/game.cpp
    src/bot.cpp
    src/protocol.cpp
)
add_library(cbcg::core ALIAS cbcg_core)

target_include_directories(cbcg_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(cbcg_core PUBLIC cxx_std_20)
set_target_properties(cbcg_core PROPERTIES CXX_EXTENSIONS OFF AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)

if(MSVC)
    target_compile_options(cbcg_core PRIVATE /W4)
else()
    target_compile_options(cbcg_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Bot tournaments: build/bot_arena hard normal
option(CBCG_CORE_BUILD_TOOLS "Build bot_arena, the bot tournament tool" ${PROJECT_IS_TOP_LEVEL})
if(CBCG_CORE_BUILD_TOOLS)
    add_executable(bot_arena tools/bot_arena.cpp)
    target_link_libraries(bot_arena PRIVATE cbcg::core)
    set_target_properties(bot_arena PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
endif()

option(CBCG_CORE_BUILD_TESTS "Build the core rules tests" ${PROJECT_IS_TOP_LEVEL})
if(CBCG_CORE_BUILD_TESTS OR CBCG_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
