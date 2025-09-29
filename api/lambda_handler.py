from mangum import Mangum
from app import app

# Create the Lambda handler
# lifespan="off" is important for Lambda to avoid startup/shutdown issues
handler = Mangum(app, lifespan="off")

# Lambda entry point
def lambda_handler(event, context):
    return handler(event, context)