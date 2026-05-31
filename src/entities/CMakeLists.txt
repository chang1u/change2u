add_library(game_entities STATIC
    Ball.cpp
    Paddle.cpp
    Brick.cpp
)

target_include_directories(game_entities
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
