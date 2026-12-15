cmake_minimum_required(VERSION 3.16)

project(CityBuildingCardGame VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(CBCG_BUILD_TESTS "Build the game rules tests" ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Multimedia Network)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Multimedia Network)

if(QT_VERSION_MAJOR EQUAL 6)
    find_package(Qt6 REQUIRED COMPONENTS StateMachine)
else()
    find_package(Qt5 REQUIRED COMPONENTS StateMachine) # Ensure Qt5 compatibility
endif()

# The rules: plain C++20, no Qt (core/).
add_subdirectory(core)

# Qt adapter over the rules: GameLogic turns UI actions into commands and
# events into signals; the reader adds texts and pictures from the INI.
add_library(cbcg_logic STATIC
    logic/cards/card.h logic/cards/card.cpp
    logic/gamelogic.h logic/gamelogic.cpp
    logic/gamesession.h logic/gamesession.cpp
    carddataconfigreader.h carddataconfigreader.cpp
)
target_include_directories(cbcg_logic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cbcg_logic PUBLIC cbcg::core Qt${QT_VERSION_MAJOR}::Core)

# The network game: a host and its clients keep one GameSession in step.
add_library(cbcg_net STATIC
    net/netmessages.h net/netmessages.cpp
    net/netconnection.h net/netconnection.cpp
    net/networkhost.h net/networkhost.cpp
    net/networkclient.h net/networkclient.cpp
)
target_link_libraries(cbcg_net PUBLIC cbcg_logic Qt${QT_VERSION_MAJOR}::Network)

set(PROJECT_SOURCES
        main.cpp
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(CityBuildingCardGame
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}

        ui/cardscrollwidget.h ui/cardscrollwidget.cpp
        ui/cardstackwidget.h ui/cardstackwidget.cpp
        ui/carditem.h ui/carditem.cpp
        ui/cardview.h ui/cardview.cpp
        ui/carddragoverlay.h ui/carddragoverlay.cpp
        ui/gamesceneboardwidget.h ui/gamesceneboardwidget.cpp
        ui/basecardwidget.h ui/basecardwidget.cpp
        ui/democardwidget.h ui/democardwidget.cpp
        ui/democardstackwidget.h ui/democardstackwidget.cpp
        ui/cardwidget.h ui/cardwidget.cpp
        ui/mainwindow.h ui/mainwindow.cpp
        ui/playerpage.h ui/playerpage.cpp
        ui/startmenu.h ui/startmenu.cpp

        gameapplication.h gameapplication.cpp
        gameapplicationbuilder.h gameapplicationbuilder.cpp

        cardImages.qrc
        gameSounds.qrc

        README.md
        ui/flowlayout.h ui/flowlayout.cpp


        network/networkmanager.h network/networkmanager.cpp
        network/server.h network/server.cpp
        network/client.h network/client.cpp
        network/jsonmessagefactory.h network/jsonmessagefactory.cpp
        network/jsons/abstractjsonstrategy.h
        network/jsons/jsongameinit.h network/jsons/jsongameinit.cpp
        network/jsons/jsongameover.h network/jsons/jsongameover.cpp
        network/jsons/jsondicerollresult.h network/jsons/jsondicerollresult.cpp
        network/jsons/jsonfinishincomestate.h network/jsons/jsonfinishincomestate.cpp
        README.ru.md


        ui/gameconfig.h ui/gameconfig.cpp
        ui/gamemainwindow.h ui/gamemainwindow.cpp

        # The table, as the Mac app (apple/) lays it out.
        ui/table/cardface.h ui/table/cardface.cpp
        ui/table/cardflight.h ui/table/cardflight.cpp
        ui/table/tablestyle.h
        ui/table/tablewidgets.h ui/table/tablewidgets.cpp
        ui/table/tabledialogs.h ui/table/tabledialogs.cpp
        ui/table/tablewindow.h ui/table/tablewindow.cpp
        ui/table/lobbywidget.h ui/table/lobbywidget.cpp
        ui/languagemanager.h ui/languagemanager.cpp
        translations/translations.qrc
    )

    # Make CardsDataConfig.ini visible in IDEs under "Configuration Files"
    source_group("Configuration Files" FILES ${CMAKE_CURRENT_SOURCE_DIR}/CardsDataConfig.ini)

    # Copy INI file to build directory on every build
    add_custom_command(TARGET CityBuildingCardGame POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_CURRENT_SOURCE_DIR}/CardsDataConfig.ini
            $<TARGET_FILE_DIR:CityBuildingCardGame>
    )
# Define target properties for Android with Qt 6 as:
#    set_property(TARGET CityBuildingCardGame APPEND PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
#                 ${CMAKE_CURRENT_SOURCE_DIR}/android)
# For more information, see https://doc.qt.io/qt-6/qt-add-executable.html#target-creation
else()
    if(ANDROID)
        add_library(CityBuildingCardGame SHARED
            ${PROJECT_SOURCES}
        )
# Define properties for Android with Qt 5 after find_package() calls as:
#    set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    else()
        add_executable(CityBuildingCardGame
            ${PROJECT_SOURCES}
        )
    endif()
endif()

target_link_libraries(CityBuildingCardGame PRIVATE cbcg_logic cbcg_net)
target_link_libraries(CityBuildingCardGame PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)
target_link_libraries(CityBuildingCardGame PRIVATE Qt${QT_VERSION_MAJOR}::StateMachine)
target_link_libraries(CityBuildingCardGame PRIVATE Qt${QT_VERSION_MAJOR}::Multimedia)

# To install CardsDataConfig.ini together with app (optional for deployment)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/CardsDataConfig.ini DESTINATION ${CMAKE_INSTALL_BINDIR})

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.CityBuildingCardGame)
endif()
set_target_properties(CityBuildingCardGame PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS CityBuildingCardGame
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(CityBuildingCardGame)
endif()

if(CBCG_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
