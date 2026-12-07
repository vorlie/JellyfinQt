add_library(jellyfinqt_core STATIC
    config/AppConfig.hpp
    config/AppConfig.cpp
    cache/ImageCache.hpp
    cache/ImageCache.cpp
    cache/MetadataCache.hpp
    cache/MetadataCache.cpp
    jellyfin/JellyfinTypes.hpp
    jellyfin/DeviceProfile.hpp
    jellyfin/DeviceProfile.cpp
    jellyfin/UrlUtils.hpp
    jellyfin/UrlUtils.cpp
    jellyfin/DiscoveryClient.hpp
    jellyfin/DiscoveryClient.cpp
    jellyfin/JellyfinClient.hpp
    jellyfin/JellyfinClient.cpp
    playback/PlaybackTypes.hpp
    playback/IPlaybackBackend.hpp
    playback/PlaybackController.hpp
    playback/PlaybackController.cpp
    session/ICredentialStore.hpp
    session/SessionManager.hpp
    session/SessionManager.cpp
)

target_include_directories(jellyfinqt_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_link_libraries(jellyfinqt_core
    PUBLIC
        Qt6::Core
        Qt6::Network
        Qt6::Sql
)

target_compile_options(jellyfinqt_core
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
