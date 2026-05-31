add_subdirectory(entities)
add_subdirectory(effects)
add_subdirectory(resources)
add_subdirectory(core)

add_executable(brick main.cpp)

target_link_libraries(brick
    PRIVATE
        game_core
        game_entities
        game_effects
        game_resources
        raylib
)

if(USE_ENET)
    target_link_libraries(brick PRIVATE enet)
    target_compile_definitions(brick PRIVATE USE_ENET)
endif()

if(USE_ENET)
    # Ensure core sources (Game.cpp) are compiled with USE_ENET so #ifdef branches are enabled
    target_compile_definitions(game_core PRIVATE USE_ENET)
endif()
