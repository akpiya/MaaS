#include <aws/lambda-runtime/runtime.h>
#include <aws/core/Aws.h>
#include <aws/core/client/ClientConfiguration.h>
#include <aws/core/utils/memory/AWSMemory.h>
#include <aws/core/utils/json/JsonSerializer.h>
#include <aws/s3/S3Client.h>
#include <aws/s3/model/GetObjectRequest.h>
#include <aws/s3/model/GetObjectResult.h>
#include <aws/s3/model/PutObjectRequest.h>
#include <aws/s3/model/PutObjectResult.h>
#include <aws/dynamodb/DynamoDBClient.h>
#include <aws/dynamodb/model/UpdateItemRequest.h>
#include <aws/dynamodb/model/UpdateItemResult.h>
#include <aws/sqs/SQSClient.h>
#include <aws/sqs/model/ListQueuesRequest.h>
#include <aws/sqs/model/ReceiveMessageRequest.h>
#include <aws/sqs/model/ReceiveMessageResult.h>
#include <aws/sqs/model/DeleteMessageRequest.h>
#include <aws/sqs/model/Message.h>
#include <aws/core/auth/AWSCredentialsProviderChain.h>

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_sinks.h>

#include <fstream>
#include <string>
#include <vector>

#include "constants.h"
#include "mesher.h"
#include "isosurfacemesher.h"
#include "exception.h"


using namespace aws::lambda_runtime;
using namespace Aws;
using namespace Aws::Auth;

// global aws clients - initialized once per Lambda container
static Aws::SQS::SQSClient* sqsClient = nullptr;
static Aws::S3::S3Client* s3Client = nullptr;
static Aws::DynamoDB::DynamoDBClient* dynamoClient = nullptr;

static void initialize_clients() {
    Aws::Client::ClientConfiguration clientConfig;

    sqsClient = new Aws::SQS::SQSClient(clientConfig);
    s3Client = new Aws::S3::S3Client(clientConfig);
    dynamoClient = new Aws::DynamoDB::DynamoDBClient(clientConfig);
}

static void download_s3_file(const Aws::String &object_id) {
    Aws::S3::Model::GetObjectRequest request;
    request.SetBucket(Constants::S3_BUCKET_NAME);
    request.SetKey("uploads/"+object_id);
    
    Aws::S3::Model::GetObjectOutcome outcome = s3Client->GetObject(request);
    if (!outcome.IsSuccess()) {
        THROW_ERROR("S3 Download Failed");
    }

    auto& stream = outcome.GetResult().GetBody();
    std::ofstream outFile(Constants::S3_OBJ_PATH, std::ios::binary); 
    outFile << stream.rdbuf();
    outFile.close();
}

static void upload_s3_file(const Aws::String &object_id) {
    Aws::S3::Model::PutObjectRequest request;
    std::string filename = "vtus/" + object_id + ".vtu";

    request.SetBucket(Constants::S3_BUCKET_NAME);
    request.SetKey(filename);

    std::shared_ptr<Aws::IOStream> inputData =
        Aws::MakeShared<Aws::FStream> ("SampleTag", Constants::S3_VTU_PATH.c_str(), std::ios_base::in | std::ios_base::binary);

    if (!*inputData) {
        THROW_ERROR("Unable to read VTU file");
    }
    
    request.SetBody(inputData);

    Aws::S3::Model::PutObjectOutcome outcome { s3Client->PutObject(request) };

    if (!outcome.IsSuccess()) {
        THROW_ERROR("S3 Upload Failed");
    }
}

static void update_dynamo_table(const Aws::String &job_id, const Aws::String &status) {
    Aws::DynamoDB::Model::UpdateItemRequest request;
    request.SetTableName(Constants::DYNAMO_TABLE_NAME);

    Aws::DynamoDB::Model::AttributeValue key_value;
    key_value.SetS(job_id);
    request.AddKey("job_id", key_value);

    request.SetUpdateExpression("SET #status = :status_value");

    request.AddExpressionAttributeNames("#status", "status");

    Aws::DynamoDB::Model::AttributeValue status_value;
    status_value.SetS(status);
    request.AddExpressionAttributeValues(":status_value", status_value);

    auto outcome = dynamoClient->UpdateItem(request);

    if (!outcome.IsSuccess()) {
        THROW_ERROR("Dynamo Update Failed");
    }
}


static invocation_response lambda_handler(invocation_request const& req) {
    std::cerr << "=== LAMBDA HANDLER INVOKED ===" << std::endl;
    std::cerr.flush();

    spdlog::info("Lambda handler invoked");

    Aws::Utils::Json::JsonValue event_json(req.payload);
    if (!event_json.WasParseSuccessful()) {
        spdlog::error("Failed to parse event JSON");
        return invocation_response::failure("Failed to parse event", "JSONParseError");
    }

    auto event_view = event_json.View();
    auto records = event_view.GetArray("Records");

    for (size_t i = 0; i < records.GetLength(); ++i) {
        auto record = records.GetItem(i);
        Aws::String message_body = record.GetString("body");

        std::cerr << "Message body: " << message_body << std::endl;
        std::cerr.flush();
        spdlog::info("Processing message: {}", message_body.c_str());

        Aws::Utils::Json::JsonValue json_msg(message_body);

        if (!json_msg.WasParseSuccessful()) {
            return invocation_response::failure(
                ("JSON parse error: " + json_msg.GetErrorMessage()).c_str(),
                "JSONParseError"
            );
        }

        auto view = json_msg.View();
        if (!view.KeyExists("object_id")) {
            return invocation_response::failure(
                "Missing 'object_id' field in message body",
                "InvalidMessageFormat"
            );
        }

        Aws::String object_id = view.GetString("object_id");

        MesherConfig config {};

        config.input_filename = Constants::S3_OBJ_PATH;
        config.output_filename = Constants::S3_VTU_PATH;
        config.vtu_format = Constants::VTU_FORMAT;
        config.grid_length = -1.0;

        IsosurfaceMesher isomesh { config };

        try {
            spdlog::info("Updating DynamoDB status to pending");
            update_dynamo_table(object_id, "pending");

            spdlog::info("Downloading S3 file");
            download_s3_file(object_id);

            spdlog::info("Running mesh processing");
            update_dynamo_table(object_id, "running");
            isomesh.run();

            spdlog::info("Uploading result to S3");
            upload_s3_file(object_id);

            spdlog::info("Updating DynamoDB status to completed");
            update_dynamo_table(object_id, "completed");

            spdlog::info("Successfully processed object_id: {}", object_id.c_str());
        }
        catch (const std::exception& e) {
            spdlog::error("Processing failed: {}", e.what());
            update_dynamo_table(object_id, "failed");
            return invocation_response::failure(e.what(), "LambdaError");
        }
    }

    // Event Source Mapping automatically deletes messages on success
    return invocation_response::success("Success", "application/json");
}


int main() {
    // Force immediate output to stderr for Lambda
    std::cerr << "=== LAMBDA MAIN STARTED ===" << std::endl;
    std::cerr.flush();

    // Configure spdlog to output to stderr for CloudWatch Logs
    auto stderr_logger = spdlog::stderr_logger_mt("lambda");
    spdlog::set_default_logger(stderr_logger);
    spdlog::set_level(spdlog::level::info);
    spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] %v");
    spdlog::flush_on(spdlog::level::info);  // Flush immediately on info and above

    spdlog::info("Lambda function starting");

    std::cerr << "=== INITIALIZING AWS SDK ===" << std::endl;
    std::cerr.flush();

    Aws::SDKOptions options;
    Aws::InitAPI(options);

    std::cerr << "=== INITIALIZING CLIENTS ===" << std::endl;

    initialize_clients();

    std::cerr << "=== RUNNING HANDLER ===" << std::endl;
    std::cerr.flush();

    run_handler(lambda_handler);

    Aws::ShutdownAPI(options);
    return 0;
}
