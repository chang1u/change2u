add_library(game_effects STATIC
    Particle.cpp
)

target_include_directories(game_effects
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(game_effects
    PUBLIC
        raylib
)
