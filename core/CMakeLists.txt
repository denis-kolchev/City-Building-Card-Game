# Game rules in plain C++20: no Qt, no UI. Built by the Qt app, and later by
# the Apple apps. Also builds on its own: cmake -S core -B build-core
cmake_minimum_required(VERSION 3.21)

project(cbcg_core VERSION 0.1 LANGUAGES CXX)

add_library(cbcg_core STATIC
    include/cbcg/cards.h
    include/cbcg/game.h
    src/game.cpp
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

option(CBCG_CORE_BUILD_TESTS "Build the core rules tests" ${PROJECT_IS_TOP_LEVEL})
if(CBCG_CORE_BUILD_TESTS OR CBCG_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
