qt_add_qml_module(jellyfinqt_mpv
    URI JellyfinQt.Player
    VERSION 1.0
    STATIC
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/JellyfinQt/Player"
    SOURCES
        MpvBackend.hpp
        MpvBackend.cpp
        MpvVideoItem.hpp
        MpvVideoItem.cpp
)

target_include_directories(jellyfinqt_mpv
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(jellyfinqt_mpv
    PUBLIC
        jellyfinqt_core
        PkgConfig::MPV
        Qt6::Gui
        Qt6::Quick
        Qt6::OpenGL
)

target_compile_options(jellyfinqt_mpv
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
