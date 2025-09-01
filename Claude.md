# Meshing as a Service

## High Level Overview

Meshing as a Service is a web application where a user uploads a surface mesh file and the service returns a full volume mesh. Eventually, I'd like there to be a payment/credit system so I can make money, but this feature can be ignored for now.

The overall product is broken down into the frontend and backend.

### Frontend

1. Accept user-uploaded .obj file and allow the client to view a rendered version of their model. Includes only basic features: rotation and zoom.
2. Verify file integrity, assign a unique tag, and upload to an S3 bucket.
3. Call backend endpoint to begin meshing process.
4. Periodically get the status of the job id and display the status to the user.
5. Once meshing is complete, retrieve the job_id and allow the user to download the final mesh. 
6. Display the volu1me mesh as the output once computed.

### Backend

The backend has two functions:
1. Support the frontend client's general house keeping services.
2. Provide some sort of API for the frontend to receive a user-uploaded surface mesh. Then compute the volume mesh and return it back to the user.

## Backend Requirements

The frontend always hits the API Gateway

1. API Gateway → Routes requests
2. EKS Cluster → C++ mesh processing service
3. S3 → File storage (input/output meshes)
4. RDS/DynamoDB → Job status tracking
5. SQS → Async job queue

## C++ Mesh Processing Service Arcitecture

### Core Components

1. HTTP Server (REST API)
    - Framework: cpp-httplib or crow
    - Endpoints: /health, /jobs, /jobs/{id}/status
    - Handles API Gateway requests
2. Job Manager
    - Receives mesh processing requests
    - Queues jobs in SQS
    - Tracks job status in database
    - Returns job IDs immediately (async)
3. Mesh Processor Worker
    - Polls SQS for jobs
    - Downloads input mesh from S3
    - Runs meshing algorithm
    - Uploads result to S3
    - Updates job status
4. Database Client
    - Job status tracking
    - User quotas/limits
    - Processing history
