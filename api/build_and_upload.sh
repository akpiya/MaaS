#!/bin/bash

# MaaS Package Build and Upload Script
# This script builds the Lambda package and uploads it to S3

set -e  # Exit on any error

# Configuration
BUCKET_NAME="maas-334960984580-us-east-1"
LAMBDA_KEY="lambda-deployments/package.zip"
AWS_PROFILE="maas-api"

echo "🚀 Building and uploading MaaS Lambda package..."

# Step 1: Clean and build Lambda package
echo "📦 Building Lambda deployment package..."
rm -rf package package.zip

mkdir -p package/web

# Install dependencies
echo "   Installing Python dependencies..."
pip install -r requirements.txt -t package/ --platform linux_x86_64 --only-binary=:all:

# Copy application files
echo "   Copying application files..."
cp -r web/build package/web/
cp app.py package/
cp lambda_handler.py package/
cp aws.py package/
cp settings.py package/

# Create deployment zip
echo "   Creating deployment package..."
cd package
zip -r ../package.zip . -x "*.pyc" "*__pycache__*" "*.DS_Store" > /dev/null
cd ..

echo "   ✅ Package created: $(ls -lh package.zip | awk '{print $5}')"

# Step 2: Upload package to S3
echo "📤 Uploading package to S3..."
AWS_PROFILE=$AWS_PROFILE aws s3 cp package.zip s3://$BUCKET_NAME/$LAMBDA_KEY

echo "   ✅ Package uploaded to s3://$BUCKET_NAME/$LAMBDA_KEY"

echo ""
echo "🎉 Build and upload complete!"
echo "   S3 Location: s3://$BUCKET_NAME/$LAMBDA_KEY"
echo "   Ready for CloudFormation deployment"