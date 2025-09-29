

AWS_REGION = "us-east-1"

MAAS_BUCKET_NAME = "maas-334960984580-us-east-1" 
MAX_S3_FILE_SIZE = 10 * 1024 * 1024 # 10 MB

DYNAMO_TABLE_NAME = "meshing-jobs-status"
DYNAMO_TTL = 15 * 60 # 15 mins

QUEUE_URL = "https://sqs.us-east-1.amazonaws.com/334960984580/meshing-jobs"
