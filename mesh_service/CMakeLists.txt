cmake_minimum_required(VERSION 3.15)
project(MeshService)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)

include(FetchContent)

FetchContent_Declare(
  asio
  GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
  GIT_TAG asio-1-30-2
)

FetchContent_Declare(
  spdlog
  GIT_REPOSITORY https://github.com/gabime/spdlog.git
  GIT_TAG v1.15.3
)

FetchContent_MakeAvailable(asio spdlog)

# Set ASIO path for Crow to find
set(ASIO_INCLUDE_DIR ${asio_SOURCE_DIR}/asio/include)

FetchContent_Declare(
    crow
    GIT_REPOSITORY https://github.com/CrowCpp/Crow.git
    GIT_TAG v1.2.1
)

FetchContent_MakeAvailable(crow)

add_executable(mesh_service src/main.cpp)

target_include_directories(mesh_service PRIVATE ${asio_SOURCE_DIR}/asio/include)
target_compile_options(mesh_service PRIVATE -Wall -Wextra -pedantic)
target_link_libraries(mesh_service PRIVATE Threads::Threads Crow::Crow spdlog::spdlog)
