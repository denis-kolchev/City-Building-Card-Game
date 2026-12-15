include(FetchContent)

FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.7.1
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(Catch2)

add_executable(cbcg_core_tests
    helpers.h
    test_income.cpp
    test_turns.cpp
    test_business_center.cpp
    test_games.cpp
    test_bots.cpp
    test_protocol.cpp
)
target_link_libraries(cbcg_core_tests PRIVATE cbcg::core Catch2::Catch2WithMain)
set_target_properties(cbcg_core_tests PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)

list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
catch_discover_tests(cbcg_core_tests TEST_PREFIX "core: ")
