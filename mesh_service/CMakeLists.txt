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
    tinyobjloader
    GIT_REPOSITORY https://github.com/tinyobjloader/tinyobjloader.git
    GIT_TAG a4e519b0a0f29c790464fcfeadfe25a7f9fa15ff
)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.17.0
)

FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG v1.15.3
)

FetchContent_Declare(
    vtu11
    GIT_REPOSITORY https://github.com/phmkopp/vtu11
    GIT_TAG 8cf8568c9f8eee16d71f6aec8649a065054a4615
)

# Find AWS SDK (system-installed via Homebrew)
find_package(AWSSDK REQUIRED COMPONENTS s3 sqs dynamodb core)

# AWS Lambda C++ Runtime
FetchContent_Declare(
    aws-lambda-runtime
    GIT_REPOSITORY https://github.com/awslabs/aws-lambda-cpp.git
    GIT_TAG d89a26aa818cf4c61fa442287e2ed548ae63c42f
)

FetchContent_MakeAvailable(bvh tinyobjloader spdlog googletest vtu11 aws-lambda-runtime)

# Source files for mesh service
set(MESH_SERVICE_SOURCES
    src/isosurfacemesher.cpp
    src/mesh_utils.cpp
    src/vertex.cpp
    src/volumemesh.cpp
)

# Main mesh_service executable
add_executable(maas_mesh_service 
    src/main.cpp
    ${MESH_SERVICE_SOURCES}
)

target_include_directories(maas_mesh_service PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/common
)

target_compile_options(maas_mesh_service PRIVATE -Wall -Wextra -pedantic)

target_link_libraries(maas_mesh_service PRIVATE
    bvh
    spdlog
    tinyobjloader
    vtu11
    aws-cpp-sdk-core
    aws-cpp-sdk-s3
    aws-cpp-sdk-sqs
    aws-cpp-sdk-dynamodb
)

# Lambda function executable
add_executable(maas_lambda_function
    src/aws/lambda_handler.cpp
    ${MESH_SERVICE_SOURCES}
)

target_include_directories(maas_lambda_function PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/common
)

target_compile_options(maas_lambda_function PRIVATE -Wall -Wextra -pedantic)

target_link_libraries(maas_lambda_function PRIVATE
    aws-lambda-runtime
    aws-cpp-sdk-core
    aws-cpp-sdk-s3
    aws-cpp-sdk-sqs
    aws-cpp-sdk-dynamodb
    bvh
    spdlog
    tinyobjloader
    vtu11
)

# Package Lambda function
# TODO: Re-enable once aws-lambda-runtime packaging is working
# aws_lambda_package_target(maas_lambda_function)

# Testing executable
add_executable(
    mesh_service_test
    tests/test_isosurfacemesher.cpp
    ${MESH_SERVICE_SOURCES}
)
target_include_directories(mesh_service_test PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/common
)

target_compile_definitions(mesh_service_test PRIVATE UNIT_TEST)
target_compile_options(mesh_service_test PRIVATE -Wall -Wextra -pedantic)
target_link_libraries(mesh_service_test PRIVATE 
    gtest_main 
    spdlog 
    tinyobjloader 
    bvh
    vtu11
)
