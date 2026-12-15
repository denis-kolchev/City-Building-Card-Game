include(FetchContent)

FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.7.1
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(Catch2)

add_executable(cbcg_qt_tests
    main.cpp
    testgame.h testgame.cpp
    test_catalog.cpp
    test_adapter.cpp
    sessiontesting.h
    test_session_roles.cpp
    test_network.cpp
)
target_link_libraries(cbcg_qt_tests PRIVATE cbcg_logic cbcg_net Catch2::Catch2)

# The card data reader looks for the INI next to the executable.
add_custom_command(TARGET cbcg_qt_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
        ${PROJECT_SOURCE_DIR}/CardsDataConfig.ini
        $<TARGET_FILE_DIR:cbcg_qt_tests>
)

list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
catch_discover_tests(cbcg_qt_tests TEST_PREFIX "qt: ")
