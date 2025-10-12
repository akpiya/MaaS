#!/bin/bash

set -e  # Exit on any error

echo "Building API Lambda Package"
echo "============================================================"
echo ""

# Step 1: Build the React frontend
echo "[1/4] Building React frontend..."
cd web
npm run build
cd ..
echo "   Frontend build complete"
echo ""

# Step 2: Clean up previous package
echo "[2/4] Cleaning up previous package..."
rm -rf api-lambda.zip package
echo "   Cleanup complete"
echo ""

# Step 3: Install Python dependencies
echo "[3/4] Installing Python dependencies..."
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
echo "   Python dependencies installed"
echo ""

# Step 4: Copy application files
echo "[4/4] Copying application files..."
# Copy web build files
cp -r web/build package/web/

# Copy Python files
cp app.py package/
cp lambda_handler.py package/
cp aws.py package/
cp settings.py package/
echo "   Application files copied"
echo ""

# Create the deployment zip
echo "Creating deployment package..."
cd package
zip -r ../api-lambda.zip . -x "*.pyc" "*__pycache__*" "*.DS_Store"
cd ..

echo ""
echo "============================================================"
echo "Package created successfully!"
echo ""
ls -lh api-lambda.zip
echo ""
echo "Contents:"
echo "  - Python application files (app.py, lambda_handler.py, etc.)"
echo "  - Python dependencies from requirements.txt"
echo "  - React frontend build in package/web/build/"
echo "============================================================"

