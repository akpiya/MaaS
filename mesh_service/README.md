# Mesh Service

The Isosurface Stuffing algorithm is implemented within this service. It lives in an AWS Lambda with a C++ Runtime. 

## Build
Run `docker build -f Dockerfile.dependencies -t mesh-service-deps:latest .` to generate a docker image

## Deploy