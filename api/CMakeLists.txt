cmake_minimum_required(VERSION 3.10)
project(maas_api)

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

FetchContent_MakeAvailable(asio)

FetchContent_Declare(
  spdlog
  GIT_REPOSITORY https://github.com/gabime/spdlog.git
  GIT_TAG v1.15.3
)

FetchContent_Declare(
    aws-sdk-cpp
    GIT_REPOSITORY https://github.com/aws/aws-sdk-cpp.git
    GIT_TAG 1.11.379
)

# Only build core and S3 components to reduce build time
set(BUILD_ONLY "core;s3" CACHE STRING "Build only core and S3 components")
set(ENABLE_TESTING OFF CACHE BOOL "Disable AWS SDK tests")

# Set ASIO path for Crow to find
set(ASIO_INCLUDE_DIR ${asio_SOURCE_DIR}/asio/include)

FetchContent_Declare(
    crow
    GIT_REPOSITORY https://github.com/CrowCpp/Crow.git
    GIT_TAG v1.2.1
)

FetchContent_MakeAvailable(spdlog crow aws-sdk-cpp)

add_executable(maas_api 
    src/main.cpp
    src/frontend_routes.cpp
    src/job_routes.cpp
    src/kubernetes_routes.cpp
)

target_include_directories(maas_api PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/common
    ${asio_SOURCE_DIR}/asio/include
)
target_compile_options(maas_api PRIVATE -Wall -Wextra -pedantic)
target_link_libraries(maas_api PRIVATE Threads::Threads Crow::Crow spdlog::spdlog aws-cpp-sdk-core aws-cpp-sdk-s3)
