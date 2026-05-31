cmake_minimum_required(VERSION 3.16)

project(hu_nao_zhuan_kuai LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(USE_ENET "Enable ENet-based LAN mode support" OFF)
if(USE_ENET)
    # Prefer in-repo third_party/enet, otherwise fall back to the external path used earlier
    if(EXISTS "${CMAKE_SOURCE_DIR}/third_party/enet/CMakeLists.txt")
        add_subdirectory("${CMAKE_SOURCE_DIR}/third_party/enet" enet_build)
    elseif(EXISTS "${CMAKE_SOURCE_DIR}/../暂时移除/enet-1.3.17/CMakeLists.txt")
        add_subdirectory("${CMAKE_SOURCE_DIR}/../暂时移除/enet-1.3.17" enet_build)
    else()
        message(FATAL_ERROR "USE_ENET is ON but ENet source not found. Put ENet in 'third_party/enet' or '../暂时移除/enet-1.3.17'.")
    endif()
endif()

find_package(raylib REQUIRED)

add_subdirectory(src)
