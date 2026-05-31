add_library(game_resources STATIC
    AudioManager.cpp
    FontManager.cpp
)

target_include_directories(game_resources
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(game_resources
    PUBLIC
        raylib
)
