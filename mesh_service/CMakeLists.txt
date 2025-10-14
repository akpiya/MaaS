cmake_minimum_required(VERSION 3.10)
project(maas_mesh_service)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Option to build Lambda target (default OFF for local development)
# When ON, assumes we're in Docker with dependencies at /opt/dependencies
option(BUILD_LAMBDA "Build Lambda function target" OFF)

# Only find_package for libraries that have actual .a/.so files
find_package(ZLIB REQUIRED)

# Configure dependencies based on build mode
if(BUILD_LAMBDA)
    # Lambda build mode - use pre-installed dependencies in Docker
    set(DEPS_INSTALL_PREFIX "/opt/dependencies")
    list(APPEND CMAKE_PREFIX_PATH ${DEPS_INSTALL_PREFIX})

    find_package(AWSSDK REQUIRED COMPONENTS s3 sqs dynamodb core)
    find_package(aws-lambda-runtime REQUIRED)

    message(STATUS "Lambda build mode - using dependencies from ${DEPS_INSTALL_PREFIX}")
else()
    # Local build mode - fetch header-only dependencies
    include(FetchContent)

    # spdlog
    FetchContent_Declare(
        spdlog
        GIT_REPOSITORY https://github.com/gabime/spdlog.git
        GIT_TAG        v1.15.3
    )
    FetchContent_MakeAvailable(spdlog)

    # tinyobjloader
    FetchContent_Declare(
        tinyobjloader
        GIT_REPOSITORY https://github.com/tinyobjloader/tinyobjloader.git
        GIT_TAG        a4e519b0a0f29c790464fcfeadfe25a7f9fa15ff
    )
    FetchContent_MakeAvailable(tinyobjloader)

    # bvh
    FetchContent_Declare(
        bvh
        GIT_REPOSITORY https://github.com/madmann91/bvh.git
        GIT_TAG        ac41ab88a32d0c247009d8ed456fd2795c1ee023
    )
    FetchContent_MakeAvailable(bvh)

    # vtu11 (header-only, just need the source)
    FetchContent_Declare(
        vtu11
        GIT_REPOSITORY https://github.com/phmkopp/vtu11.git
        GIT_TAG        8cf8568c9f8eee16d71f6aec8649a065054a4615
    )
    FetchContent_MakeAvailable(vtu11)

    message(STATUS "Local build mode - using FetchContent for dependencies")
endif()

# Source files for mesh service
set(MESH_SERVICE_SOURCES
    src/isosurfacemesher.cpp
    src/vertex.cpp
    src/volumemesh.cpp
)

# Main mesh_service executable (always built)
add_executable(maas_mesh_service
    src/main.cpp
    ${MESH_SERVICE_SOURCES}
)

target_include_directories(maas_mesh_service PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/common
)

# Add dependency includes based on build mode
if(BUILD_LAMBDA)
    target_include_directories(maas_mesh_service PRIVATE
        ${DEPS_INSTALL_PREFIX}/include
    )
else()
    target_include_directories(maas_mesh_service PRIVATE
        ${spdlog_SOURCE_DIR}/include
        ${tinyobjloader_SOURCE_DIR}
        ${bvh_SOURCE_DIR}/src
        ${vtu11_SOURCE_DIR}
    )
endif()

target_compile_options(maas_mesh_service PRIVATE -Wall -Wextra -pedantic)

target_link_libraries(maas_mesh_service PRIVATE
    ZLIB::ZLIB
)

# Lambda function executable (only built when BUILD_LAMBDA=ON)
if(BUILD_LAMBDA)
    add_executable(maas_lambda_function
        src/lambda_handler.cpp
        ${MESH_SERVICE_SOURCES}
    )

    target_include_directories(maas_lambda_function PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/common
        ${DEPS_INSTALL_PREFIX}/include
    )

    target_compile_options(maas_lambda_function PRIVATE -Wall -Wextra -pedantic)

    target_link_libraries(maas_lambda_function PRIVATE
        AWS::aws-lambda-runtime
        ${AWSSDK_LINK_LIBRARIES}
        ZLIB::ZLIB
    )

    # Package Lambda function
    aws_lambda_package_target(maas_lambda_function)

    message(STATUS "Lambda target enabled - will build maas_lambda_function")
else()
    message(STATUS "Lambda target disabled - building local executable only")
    message(STATUS "To build Lambda: cmake -DBUILD_LAMBDA=ON ..")
endif()
