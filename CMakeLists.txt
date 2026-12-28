cmake_minimum_required(VERSION 3.21)
project(jfintvbox VERSION 0.0.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(APP_ID io.github.pjobson.jfintvbox)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Qml Quick Network DBus Test)
find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)
include(GNUInstallDirs)
qt_standard_project_setup(REQUIRES 6.5)

qt_add_library(core STATIC
    src/appsettings.cpp src/appsettings.h
    src/artfile.cpp src/artfile.h
    src/itemmapper.cpp src/itemmapper.h
    src/itemsmodel.cpp src/itemsmodel.h
    src/jellyfinclient.cpp src/jellyfinclient.h
    src/playbacksession.cpp src/playbacksession.h)
target_include_directories(core PUBLIC src)
target_compile_definitions(core PUBLIC APP_VERSION="${PROJECT_VERSION}" APP_ID="${APP_ID}")
target_compile_options(core PUBLIC -Wall -Wextra)
target_link_libraries(core PUBLIC Qt6::Core Qt6::Gui Qt6::Network)

qt_add_executable(jfintvbox
    src/main.cpp
    src/artprovider.cpp src/artprovider.h
    src/clockformat.cpp src/clockformat.h
    src/idleinhibitor.cpp src/idleinhibitor.h
    src/inputfilter.cpp src/inputfilter.h
    src/mpvitem.cpp src/mpvitem.h)

set(QML_FILES
    qml/Main.qml qml/Theme.qml qml/Sorting.qml qml/TvButton.qml qml/Card.qml qml/CardRow.qml
    qml/CardGrid.qml qml/LetterRail.qml qml/NavBar.qml qml/Keyboard.qml
    qml/ChoiceDialog.qml qml/StatusText.qml qml/LoginPage.qml qml/HomePage.qml
    qml/FolderPage.qml qml/VideosPage.qml qml/SearchPage.qml qml/SettingsPage.qml qml/PlayerPage.qml)
set(QML_ICONS
    qml/icons/play.svg qml/icons/pause.svg qml/icons/next.svg qml/icons/audio.svg
    qml/icons/subtitles.svg qml/icons/folder.svg qml/icons/film.svg qml/icons/check.svg
    qml/icons/restart.svg qml/icons/delete.svg)
# Leave "qml/" out of the resource paths: next to a qmldir file, Theme and
# Sorting are known to be singletons.
foreach(file IN LISTS QML_FILES QML_ICONS)
    string(REGEX REPLACE "^qml/" "" alias ${file})
    set_source_files_properties(${file} PROPERTIES QT_RESOURCE_ALIAS ${alias})
endforeach()
set_source_files_properties(qml/Theme.qml qml/Sorting.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(jfintvbox
    URI JFinTVBox
    VERSION 1.0
    QML_FILES ${QML_FILES}
    RESOURCES ${QML_ICONS})
target_link_libraries(jfintvbox PRIVATE core Qt6::Qml Qt6::Quick Qt6::DBus PkgConfig::MPV)

install(TARGETS jfintvbox RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/${APP_ID}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/${APP_ID}.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
foreach(size 48 64 128 256)
    install(FILES data/icons/${size}.png RENAME ${APP_ID}.png
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps)
endforeach()
install(FILES jfinbox.png RENAME ${APP_ID}.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps)

enable_testing()
qt_add_executable(tst_core tests/tst_core.cpp)
target_link_libraries(tst_core PRIVATE core Qt6::Test)
add_test(NAME core COMMAND tst_core)
