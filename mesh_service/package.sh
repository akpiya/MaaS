#!/bin/bash
set -e

# Configuration
CONTAINER_NAME="mesh-service-lambda"
IMAGE_NAME="mesh-service-deps:latest"
SOURCE_DIR="$(pwd)"
BUILD_DIR="build"
OUTPUT_ZIP="mesh-service-lambda.zip"

# Clean up any existing container with the same name
echo "==> Cleaning up any existing container..."
docker rm -f ${CONTAINER_NAME} 2>/dev/null || true

echo "==> Starting build container..."
docker run --name ${CONTAINER_NAME} \
    --entrypoint bash \
    -v ${SOURCE_DIR}:/workspace \
    -w /workspace \
    ${IMAGE_NAME} \
    -c "
        set -e
        echo '==> Creating build directory...'
        mkdir -p ${BUILD_DIR}
        cd ${BUILD_DIR}
        
        echo '==> Running CMake...'
        cmake -DCMAKE_PREFIX_PATH=\${INSTALL_PREFIX} \
              -DCMAKE_BUILD_TYPE=Release \
              -DBUILD_LAMBDA=ON ..
        
        echo '==> Building executable...'
        cmake --build . -j\$(nproc)
        
        echo '==> Packaging Lambda...'
        # Copy executable to root of zip
        cp maas_lambda_function bootstrap
        
        zip -j ${OUTPUT_ZIP} bootstrap
        
       
        echo '==> Build complete!'
        ls -lh ${OUTPUT_ZIP}
    "

echo "==> Copying artifacts from container..."
docker cp ${CONTAINER_NAME}:/workspace/${BUILD_DIR}/${OUTPUT_ZIP} ./${OUTPUT_ZIP}

echo "==> Cleaning up container..."
docker rm ${CONTAINER_NAME}
