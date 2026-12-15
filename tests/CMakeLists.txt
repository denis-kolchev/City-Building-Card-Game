include(FetchContent)

FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.7.1
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(Catch2)

add_executable(cbcg_rules_tests
    main.cpp
    testgame.h testgame.cpp
    test_cards.cpp
    test_activation_order.cpp
    test_turns.cpp
    test_full_game.cpp
)
target_link_libraries(cbcg_rules_tests PRIVATE cbcg_logic Catch2::Catch2)

# The card data reader looks for the INI next to the executable.
add_custom_command(TARGET cbcg_rules_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
        ${PROJECT_SOURCE_DIR}/CardsDataConfig.ini
        $<TARGET_FILE_DIR:cbcg_rules_tests>
)

list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
catch_discover_tests(cbcg_rules_tests)
