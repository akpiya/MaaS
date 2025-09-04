#include <spdlog/spdlog.h>
#include <uuid/uuid.h>
#include <ctime>
#include <crow.h>
#include <aws/core/Aws.h>
#include <aws/s3/S3Client.h>
#include <aws/s3/model/PutObjectRequest.h>

#include "job_routes.h"
#include "constants.h"

void init_job_endpoints(crow::SimpleApp& app)
{
    // Endpoint to get signed S3 upload URL
    CROW_ROUTE(app, "/api/upload/url").methods("GET"_method)
    ([](const crow::request& req) {
        try {
            // Generate unique filename with UUID
            uuid_t uuid;
            uuid_generate(uuid);
            char uuid_str[37];
            uuid_unparse(uuid, uuid_str);
            
            std::string object_key = "uploads/" 
                + std::string(Constants::OBJ_BUCKET_NAME) 
                + ".obj";
            
            // Initialize AWS SDK
            Aws::SDKOptions options;
            Aws::InitAPI(options);
            
            // Create S3 client
            Aws::Client::ClientConfiguration config;
            config.region = "us-east-1"; // TODO: Make configurable
            Aws::S3::S3Client s3_client(config);
            
            // Create presigned URL request
            Aws::S3::Model::PutObjectRequest put_request;
            put_request.SetBucket(std::string(Constants::OBJ_BUCKET_NAME));
            put_request.SetKey(object_key);
            put_request.SetContentType("application/octet-stream");
            
            // Generate presigned URL (valid for 1 hour)
            std::string presigned_url = s3_client.GeneratePresignedUrl(
                std::string(Constants::OBJ_BUCKET_NAME), 
                object_key, 
                Aws::Http::HttpMethod::HTTP_PUT,
                Constants::PRESIGNED_URL_EXPIRY_SEC
            );
            
            crow::json::wvalue response;
            response["upload_url"] = presigned_url;
            response["object_key"] = object_key;
            response["job_id"] = uuid_str;
            response["expires_in"] = Constants::PRESIGNED_URL_EXPIRY_SEC;
            
            spdlog::info("Generated signed upload URL for job_id: {}", uuid_str);
            
            Aws::ShutdownAPI(options);
            return crow::response(200, response);
        }
        catch (const std::exception& e) {
            spdlog::error("Error generating signed upload URL: {}", e.what());
            crow::json::wvalue error;
            error["error"] = "Failed to generate signed upload URL";
            return crow::response(500, error);
        }
    });
    
    // Health check endpoint
    CROW_ROUTE(app, "/api/health").methods("GET"_method)
    ([]() {
        crow::json::wvalue response;
        response["status"] = "healthy";
        response["timestamp"] = std::time(nullptr);
        return crow::response(200, response);
    });
}