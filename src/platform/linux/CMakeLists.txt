find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
pkg_check_modules(WAYLAND_PROTOCOLS REQUIRED wayland-protocols)
pkg_get_variable(WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)

set(IDLE_INHIBIT_XML "${WAYLAND_PROTOCOLS_DIR}/unstable/idle-inhibit/idle-inhibit-unstable-v1.xml")
set(IDLE_INHIBIT_HEADER "${CMAKE_CURRENT_BINARY_DIR}/idle-inhibit-unstable-v1-client-protocol.h")
set(IDLE_INHIBIT_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/idle-inhibit-unstable-v1-client-protocol.c")

add_custom_command(
    OUTPUT "${IDLE_INHIBIT_HEADER}"
    COMMAND "${WAYLAND_SCANNER}" client-header "${IDLE_INHIBIT_XML}" "${IDLE_INHIBIT_HEADER}"
    DEPENDS "${IDLE_INHIBIT_XML}"
    VERBATIM
)

add_custom_command(
    OUTPUT "${IDLE_INHIBIT_SOURCE}"
    COMMAND "${WAYLAND_SCANNER}" private-code "${IDLE_INHIBIT_XML}" "${IDLE_INHIBIT_SOURCE}"
    DEPENDS "${IDLE_INHIBIT_XML}" "${IDLE_INHIBIT_HEADER}"
    VERBATIM
)

add_library(jellyfinqt_platform_linux STATIC
    WaylandIdleInhibitor.hpp
    WaylandIdleInhibitor.cpp
    MprisService.hpp
    MprisService.cpp
    DiscordRpcService.hpp
    DiscordRpcService.cpp
    NotificationService.hpp
    NotificationService.cpp
    "${IDLE_INHIBIT_HEADER}"
    "${IDLE_INHIBIT_SOURCE}"
)

target_include_directories(jellyfinqt_platform_linux
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/../..
        ${CMAKE_CURRENT_BINARY_DIR}
)

target_link_libraries(jellyfinqt_platform_linux
    PUBLIC
        jellyfinqt_core
        Qt6::Gui
        Qt6::GuiPrivate
        Qt6::DBus
        Qt6::Network
        PkgConfig::WAYLAND_CLIENT
)

target_compile_options(jellyfinqt_platform_linux
    PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wpedantic>
)
