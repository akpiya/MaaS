import boto3
from settings import AWS_REGION

def get_s3_client():
    return boto3.client("s3", region_name=AWS_REGION)

def get_sqs_client():
    return boto3.client("sqs", region_name=AWS_REGION)

def get_dynamo_client():
    return boto3.client("dynamodb", region_name=AWS_REGION)
