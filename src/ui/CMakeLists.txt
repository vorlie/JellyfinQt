qt_add_qml_module(jellyfinqt_ui
    URI JellyfinQt.UI
    VERSION 1.0
    STATIC
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/JellyfinQt/UI"
    DEPENDENCIES
        JellyfinQt.Player
    SOURCES
        models/AppViewModel.hpp
        models/AppViewModel.cpp
        models/ArtworkImageProvider.hpp
        models/ArtworkImageProvider.cpp
        models/DetailViewModel.hpp
        models/DetailViewModel.cpp
        models/HomeViewModel.hpp
        models/HomeViewModel.cpp
        models/LibraryViewModel.hpp
        models/LibraryViewModel.cpp
        models/MediaListModel.hpp
        models/MediaListModel.cpp
        models/PlayerViewModel.hpp
        models/PlayerViewModel.cpp
        models/SearchViewModel.hpp
        models/SearchViewModel.cpp
        models/SettingsViewModel.hpp
        models/SettingsViewModel.cpp
    QML_FILES
        qml/Main.qml
        qml/components/MediaCard.qml
        qml/components/MediaRow.qml
        qml/components/PlayerOsd.qml
        qml/pages/ConnectPage.qml
        qml/pages/AppShellPage.qml
        qml/pages/HomePage.qml
        qml/pages/LibraryPage.qml
        qml/pages/DetailPage.qml
        qml/pages/SearchPage.qml
        qml/pages/PlayerPage.qml
        qml/pages/SettingsPage.qml
)

target_include_directories(jellyfinqt_ui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/models
)

target_link_libraries(jellyfinqt_ui
    PUBLIC
        jellyfinqt_core
        jellyfinqt_mpv
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::QuickDialogs2
        Qt6::Widgets
        Qt6::Svg
        KF6::Kirigami
)

target_compile_options(jellyfinqt_ui
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
