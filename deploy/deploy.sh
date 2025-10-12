#!/bin/bash

# MaaS Full Deployment Script
# Orchestrates the deployment of both infrastructure and application stacks

set -e  # Exit on any error

# Configuration
AWS_PROFILE="admin"
REGION="us-east-1"
INFRASTRUCTURE_STACK_NAME="maas-infrastructure"
APPLICATION_STACK_NAME="maas-application"
PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"

echo "MaaS Deployment Script"
echo "============================================================"
echo "Region: $REGION"
echo "Infrastructure Stack: $INFRASTRUCTURE_STACK_NAME"
echo "Application Stack: $APPLICATION_STACK_NAME"
echo "============================================================"
echo ""

# Step 1: Deploy Infrastructure Stack
echo "[1/4] Deploying Infrastructure Stack (S3, SQS, DynamoDB, IAM)..."
AWS_PROFILE=$AWS_PROFILE aws cloudformation deploy \
    --template-file "$PROJECT_ROOT/deploy/infrastructure-stack.yaml" \
    --stack-name $INFRASTRUCTURE_STACK_NAME \
    --capabilities CAPABILITY_NAMED_IAM \
    --region $REGION

echo "   Infrastructure stack deployed successfully"
echo ""

# Step 2: Get S3 bucket name from stack outputs
echo "[2/4] Retrieving S3 bucket name from infrastructure stack..."
BUCKET_NAME=$(AWS_PROFILE=$AWS_PROFILE aws cloudformation describe-stacks \
    --stack-name $INFRASTRUCTURE_STACK_NAME \
    --region $REGION \
    --query "Stacks[0].Outputs[?OutputKey=='BucketName'].OutputValue" \
    --output text)

echo "   Bucket Name: $BUCKET_NAME"
echo ""

# Step 3: Build and upload Lambda packages
echo "[3/4] Building and uploading Lambda packages..."
cd "$PROJECT_ROOT/deploy"
./upload_packages.sh
echo ""

# Step 4: Deploy Application Stack
echo "[4/4] Deploying Application Stack (Lambdas, API Gateway)..."
AWS_PROFILE=$AWS_PROFILE aws cloudformation deploy \
    --template-file "$PROJECT_ROOT/deploy/application-stack.yaml" \
    --stack-name $APPLICATION_STACK_NAME \
    --parameter-overrides InfrastructureStackName=$INFRASTRUCTURE_STACK_NAME \
    --region $REGION

echo "   Application stack deployed successfully"
echo ""

# Get API Gateway endpoint
API_ENDPOINT=$(AWS_PROFILE=$AWS_PROFILE aws cloudformation describe-stacks \
    --stack-name $APPLICATION_STACK_NAME \
    --region $REGION \
    --query "Stacks[0].Outputs[?OutputKey=='APIGatewayEndpoint'].OutputValue" \
    --output text)

# Summary
echo "============================================================"
echo "Deployment Complete!"
echo ""
echo "Stack Information:"
echo "  Infrastructure Stack: $INFRASTRUCTURE_STACK_NAME"
echo "  Application Stack:    $APPLICATION_STACK_NAME"
echo "  S3 Bucket:            $BUCKET_NAME"
echo "  API Endpoint:         $API_ENDPOINT"
echo ""
echo "To update Lambda code only:"
echo "  1. Run: ./upload_packages.sh"
echo "  2. Update Lambda functions via AWS Console or CLI"
echo ""
echo "To tear down:"
echo "  1. Delete application stack first: aws cloudformation delete-stack --stack-name $APPLICATION_STACK_NAME"
echo "  2. Delete infrastructure stack: aws cloudformation delete-stack --stack-name $INFRASTRUCTURE_STACK_NAME"
echo "============================================================"
