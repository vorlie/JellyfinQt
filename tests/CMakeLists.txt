add_library(jellyfinqt_mock_server STATIC
    mock_server/MockJellyfinServer.hpp
    mock_server/MockJellyfinServer.cpp
)

target_include_directories(jellyfinqt_mock_server
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(jellyfinqt_mock_server
    PUBLIC
        Qt6::Core
        Qt6::Network
)

target_compile_options(jellyfinqt_mock_server
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

function(add_jellyfinqt_test target_name source_file)
    add_executable(${target_name} ${source_file})
    target_link_libraries(${target_name}
        PRIVATE
            jellyfinqt_core
            jellyfinqt_mock_server
            Qt6::Test
            ${ARGN}
    )
    target_compile_options(${target_name}
        PRIVATE
            -Wall
            -Wextra
            -Wpedantic
    )
    add_test(NAME ${target_name} COMMAND ${target_name})
endfunction()

add_jellyfinqt_test(test_url_and_types test_url_and_types.cpp)
add_jellyfinqt_test(test_jellyfin_client test_jellyfin_client.cpp)
add_jellyfinqt_test(test_session_manager test_session_manager.cpp)
add_jellyfinqt_test(test_cache test_cache.cpp)
add_jellyfinqt_test(test_browsing_and_models test_browsing_and_models.cpp jellyfinqt_ui Qt6::Widgets)
add_jellyfinqt_test(test_playback_controller test_playback_controller.cpp)
add_jellyfinqt_test(test_settings_and_mpris test_settings_and_mpris.cpp jellyfinqt_platform_linux)
