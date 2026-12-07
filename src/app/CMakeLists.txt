add_executable(jellyfinqt
    main.cpp
)

target_link_libraries(jellyfinqt
    PRIVATE
        jellyfinqt_core
        jellyfinqt_keychain
        jellyfinqt_mpv
        jellyfinqt_mpvplugin
        jellyfinqt_platform_linux
        jellyfinqt_ui
        jellyfinqt_uiplugin
        Qt6::Widgets
        Qt6::Quick
        Qt6::QuickControls2
        KF6::Kirigami
        KF6::IconThemes
)

target_compile_options(jellyfinqt
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

install(TARGETS jellyfinqt
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
