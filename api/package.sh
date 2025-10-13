#!/bin/bash

set -e  # Exit on any error

echo "Building API Lambda Package"
echo "============================================================"
echo ""

# Step 1: Clean up previous package
echo "[1/3] Cleaning up previous package..."
rm -rf api-lambda.zip package
echo "   Cleanup complete"
echo ""

# Step 2: Install Python dependencies
echo "[2/3] Installing Python dependencies..."
# Create package directory
mkdir -p package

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

# Step 3: Copy application files
echo "[3/3] Copying application files..."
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
echo ""
echo "============================================================"

