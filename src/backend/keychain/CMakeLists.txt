add_library(jellyfinqt_keychain STATIC
    QtKeychainStore.hpp
    QtKeychainStore.cpp
)

target_link_libraries(jellyfinqt_keychain
    PUBLIC
        jellyfinqt_core
        Qt6Keychain::Qt6Keychain
)

target_compile_options(jellyfinqt_keychain
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
