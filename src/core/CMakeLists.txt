add_library(game_core STATIC
    Game.cpp
)

target_include_directories(game_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(game_core
    PUBLIC
        game_entities
        game_effects
        game_resources
        raylib
)
