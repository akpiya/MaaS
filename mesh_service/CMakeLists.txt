cmake_minimum_required(VERSION 3.10)
project(maas_mesh_service)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

FetchContent_Declare(
    bvh
    GIT_REPOSITORY https://github.com/madmann91/bvh.git
    GIT_TAG ac41ab88a32d0c247009d8ed456fd2795c1ee023
)

FetchContent_Declare(
    objloader
    GIT_REPOSITORY https://github.com/Bly7/OBJ-Loader.git
    GIT_TAG 03b06bf50bca2953a0ccd2d2ba373b27f46eecf2
)

FetchContent_MakeAvailable(bvh objloader)

add_executable(
    maas_mesh_service 
    src/main.cpp
)

target_include_directories(maas_mesh_service PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/common
    ${objloader_SOURCE_DIR}
)
target_compile_options(maas_mesh_service PRIVATE -Wall -Wextra -pedantic)
target_link_libraries(maas_mesh_service PRIVATE bvh)
