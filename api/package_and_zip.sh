#!/bin/bash

# Clean up previous package
rm -rf package.zip package

# Create package directory
mkdir -p package/web

# Install dependencies to package directory
pip install -r requirements.txt -t package/

# Copy web build files
cp -r web/build package/web/

# Copy Python files
cp app.py package/
cp lambda_handler.py package/
cp aws.py package/
cp settings.py package/

# Create the deployment zip
cd package
zip -r ../package.zip . -x "*.pyc" "*__pycache__*" "*.DS_Store"
cd ..

echo "Package created: package.zip"
ls -lh package.zip

