cmake_minimum_required(VERSION 3.10)
project(maas_mesh_service)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Only find_package for libraries that have actual .a/.so files
find_package(ZLIB REQUIRED)
find_package(AWSSDK REQUIRED COMPONENTS s3 sqs dynamodb core)
find_package(aws-lambda-runtime REQUIRED)

# REMOVE these - they're header-only:
# find_package(tinyobjloader REQUIRED)
# find_package(spdlog REQUIRED)
# find_package(bvh REQUIRED)
# find_package(vtu11 REQUIRED)

# Source files for mesh service
set(MESH_SERVICE_SOURCES
    src/isosurfacemesher.cpp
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
    ${CMAKE_INSTALL_PREFIX}/include  # Add this for header-only libs
)

target_compile_options(maas_mesh_service PRIVATE -Wall -Wextra -pedantic)

target_link_libraries(maas_mesh_service PRIVATE
    # REMOVE: bvh, spdlog, tinyobjloader, vtu11
    ${AWSSDK_LINK_LIBRARIES}
    ZLIB::ZLIB
)

# Lambda function executable
add_executable(maas_lambda_function
    src/lambda_handler.cpp
    ${MESH_SERVICE_SOURCES}
)

target_include_directories(maas_lambda_function PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/common
    ${CMAKE_INSTALL_PREFIX}/include  # Header-only libs available here
)

target_compile_options(maas_lambda_function PRIVATE -Wall -Wextra -pedantic)

target_link_libraries(maas_lambda_function PRIVATE
    AWS::aws-lambda-runtime
    ${AWSSDK_LINK_LIBRARIES}
    ZLIB::ZLIB
    # REMOVE: bvh, spdlog, tinyobjloader, vtu11
)

# Package Lambda function
aws_lambda_package_target(maas_lambda_function)
