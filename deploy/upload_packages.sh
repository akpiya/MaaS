#!/bin/bash

# MaaS Deploy Script
# Packages both API and Mesh Service Lambdas and uploads them to S3

set -e  # Exit on any error

# Configuration
BUCKET_NAME="maas-334960984580-us-east-1"
AWS_PROFILE="admin"
PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"

echo "MaaS Deployment - Building and Uploading Lambda Packages"
echo "============================================================"
echo ""

# Step 1: Build API Lambda
echo "[1/4] Building API Lambda package..."
cd "$PROJECT_ROOT/api"
./package.sh
echo ""

# Step 2: Build Mesh Service Lambda
echo "[2/4] Building Mesh Service Lambda package..."
cd "$PROJECT_ROOT/mesh_service"
./package.sh
echo ""

# Step 3: Upload API Lambda to S3
echo "[3/4] Uploading API Lambda to S3..."
cd "$PROJECT_ROOT/api"
API_ZIP="api-lambda.zip"
API_S3_KEY="lambda-deployments/api-lambda.zip"

if [ ! -f "$API_ZIP" ]; then
    echo "Error: $API_ZIP not found!"
    exit 1
fi

AWS_PROFILE=$AWS_PROFILE aws s3 cp $API_ZIP s3://$BUCKET_NAME/$API_S3_KEY
echo "   Uploaded to s3://$BUCKET_NAME/$API_S3_KEY"
echo ""

# Step 4: Upload Mesh Service Lambda to S3
echo "[4/4] Uploading Mesh Service Lambda to S3..."
cd "$PROJECT_ROOT/mesh_service"
MESH_ZIP="mesh-service-lambda.zip"
MESH_S3_KEY="lambda-deployments/mesh-service-lambda.zip"

if [ ! -f "$MESH_ZIP" ]; then
    echo "Error: $MESH_ZIP not found!"
    exit 1
fi

AWS_PROFILE=$AWS_PROFILE aws s3 cp $MESH_ZIP s3://$BUCKET_NAME/$MESH_S3_KEY
echo "   Uploaded to s3://$BUCKET_NAME/$MESH_S3_KEY"
echo ""

# Summary
echo "============================================================"
echo "Deployment Complete!"
echo ""
echo "Packages uploaded:"
echo "  API Lambda:          s3://$BUCKET_NAME/$API_S3_KEY"
echo "  Mesh Service Lambda: s3://$BUCKET_NAME/$MESH_S3_KEY"
echo ""
echo "Next steps:"
echo "  1. Deploy CloudFormation stack: ./deploy_stack.sh"
echo "  2. Or update existing stack with new Lambda code"
echo "============================================================"
