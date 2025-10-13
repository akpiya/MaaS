import logging
from pathlib import Path

from fastapi import FastAPI, HTTPException
from fastapi.responses import HTMLResponse, FileResponse
from fastapi.middleware.cors import CORSMiddleware

from aws import get_s3_client, get_sqs_client, get_dynamo_client
from settings import MAAS_BUCKET_NAME, QUEUE_URL, DYNAMO_TABLE_NAME, MAX_S3_FILE_SIZE, DYNAMO_TTL
from pydantic import BaseModel

import uuid
import json
import time

logging.basicConfig(level=logging.INFO)

API_ROOT_PATH = Path(__file__).parent
WEB_BUILD_PATH = API_ROOT_PATH / "web" / "build"

logging.info(f"Looking for web content in {WEB_BUILD_PATH}")

app = FastAPI()

# Configure CORS
app.add_middleware(
    CORSMiddleware,
    allow_origins=[
        "https://akpiya.github.io",  # GitHub Pages domain
        "http://localhost:3000",      # Local development
    ],
    allow_credentials=True,
    allow_methods=["*"],  # Allow all methods (GET, POST, OPTIONS, etc.)
    allow_headers=["*"],  # Allow all headers
)

s3_client = get_s3_client()
sqs_client = get_sqs_client()
dynamo_client = get_dynamo_client()

class SubmitJobRequest(BaseModel):
    object_id: str

def query_status_table(key: str):
    response = dynamo_client.get_item(
        TableName=DYNAMO_TABLE_NAME,
        Key={
            "job_id": {"S" : key}
        }
    )
    return response.get("Item")


@app.get("/api/health")
async def health():
    return {"status": "ok", "message": "API is running"}


@app.get("/", response_class=HTMLResponse)
async def serve_html():
    index_path = WEB_BUILD_PATH / "index.html"
    logging.info(f"index_path: {index_path}")

    if not index_path.is_file():
        raise HTTPException(status_code=404, detail="Index file not found")

    return FileResponse(index_path, media_type="text/html")


@app.get("/static/css/{path:path}")
async def serve_css(path: str):
    css_path = WEB_BUILD_PATH / "static" / "css" / path
    if not css_path.is_file():
        raise HTTPException(status_code=404, detail="CSS not found")

    return FileResponse(css_path, media_type="text/css")


@app.get("/static/js/{path:path}")
async def serve_js(path: str):
    js_path = WEB_BUILD_PATH / "static" / "js" / path
    if not js_path.is_file():
        raise HTTPException(status_code=404, detail="JS not found")
    return FileResponse(js_path, media_type="application/javascript")


@app.post("/api/uploads/presigned-url")
async def generate_presigned_post():
    id = str(uuid.uuid4())
    object_key = f"uploads/{id}"
    try:
        response = s3_client.generate_presigned_post(
            Bucket=MAAS_BUCKET_NAME,
            Key=object_key,
            Fields={},
            Conditions=[["content-length-range", 1, MAX_S3_FILE_SIZE]], # up to 10 MB
            ExpiresIn=300  # 5 minutes - increased to account for potential clock skew
        )
        logging.info(f"/generate-upload-url successful for object {id}")
        logging.info(f"Server time: {time.strftime('%Y-%m-%d %H:%M:%S UTC', time.gmtime())}")
        logging.info(f"Generated presigned URL: {response['url']}")
        logging.info(f"Generated fields: {response['fields']}")
        response["object_id"] = id
        return response
    except Exception as e:
        logging.error(f"/generate-upload-url endpoint failed {e}")
        raise HTTPException(status_code=500, detail=f"Failed to generate URL: {e}")


@app.post("/api/jobs")
async def submit_job(request: SubmitJobRequest):
    try:
        object_id = request.object_id
        if not object_id:
            raise HTTPException(status_code=400, detail="object_id is required")
        entry = query_status_table(object_id)
        if entry:
            raise HTTPException(status_code=400, detail="job has already been submitted")

        response = sqs_client.send_message(
            QueueUrl=QUEUE_URL,
            MessageBody=json.dumps({"object_id": object_id})
        )

        if response.get("ResponseMetadata", {}).get("HTTPStatusCode") != 200:
            raise HTTPException(status_code=400, detail="SQS submit failed")
        
        expiry_time = int(time.time()) + DYNAMO_TTL

        dynamo_client.put_item(
            TableName=DYNAMO_TABLE_NAME,
            Item = {
                "job_id" : {"S": object_id},
                "status" : {"S": "pending"},
                "expiry_time" : {"N": str(expiry_time)}
            }
        )
        logging.info(f"/submit-job successful for object {object_id}")
        return {"status": "ok"}
    
    except Exception as e:
        logging.error("/submit-job failed")
        raise HTTPException(status_code=500, detail=f"Failed to submit job: {e}")


@app.get("/api/jobs/{job_id}/status")
async def get_job_status(job_id: str):
    item = query_status_table(job_id)
    logging.info(f"/api/jobs/{job_id}/status query successful")
    if not item:
        return {"status" : "unavailable"}
    # Extract the actual string value from DynamoDB's {"S": "value"} format
    status_obj = item.get("status", {})
    status_value = status_obj.get("S", "unavailable") if isinstance(status_obj, dict) else "unavailable"
    return {"status": status_value}


@app.get("/api/jobs/{job_id}/download")
async def get_download_url(job_id: str):
    download_key = f"vtus/{job_id}"
    url = s3_client.generate_presigned_url(
        "get_object",
        Params={"Bucket": MAAS_BUCKET_NAME, "Key": download_key}
    )
    return {"url": url}
