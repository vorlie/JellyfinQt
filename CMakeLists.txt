cmake_minimum_required(VERSION 3.25)

project(JellyfinQt VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(GNUInstallDirs)
include(CTest)

# Qt6::GuiPrivate is required for QNativeInterface::QWaylandWindow::surface()
# used by WaylandIdleInhibitor (zwp_idle_inhibit_manager_v1).
set(QT_NO_PRIVATE_MODULE_WARNING ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS
    Core
    Gui
    GuiPrivate
    Widgets
    Quick
    QuickControls2
    QuickDialogs2
    OpenGL
    Network
    Sql
    Svg
    DBus
    Test
)

qt_standard_project_setup(REQUIRES 6.8)

find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)

find_package(KF6Kirigami REQUIRED)
find_package(KF6IconThemes REQUIRED)
find_package(Qt6Keychain REQUIRED)

add_subdirectory(src/core)
add_subdirectory(src/backend/keychain)
add_subdirectory(src/backend/mpv)
add_subdirectory(src/platform/linux)
add_subdirectory(src/ui)
add_subdirectory(src/app)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

install(FILES data/org.jellyfinqt.JellyfinQt.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES data/org.jellyfinqt.JellyfinQt.metainfo.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo
)
install(FILES data/icons/org.jellyfinqt.JellyfinQt.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
)
