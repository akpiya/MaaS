#!/bin/bash

# Clean up previous package
rm -rf api-lambda.zip package

# Create package directory
mkdir -p package/web

# Install dependencies to package directory
# Use --platform and --only-binary to get Linux x86_64 compatible packages
pip install -r requirements.txt -t package/ \
    --platform manylinux2014_x86_64 \
    --implementation cp \
    --python-version 3.13 \
    --only-binary=:all: \
    --upgrade

# Copy web build files
cp -r web/build package/web/

# Copy Python files
cp app.py package/
cp lambda_handler.py package/
cp aws.py package/
cp settings.py package/

# Create the deployment zip
cd package
zip -r ../api-lambda.zip . -x "*.pyc" "*__pycache__*" "*.DS_Store"
cd ..

echo "Package created: api-lambda.zip"
ls -lh api-lambda.zip

