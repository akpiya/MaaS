#include <aws/lambda-runtime/runtime.h>
#include <aws/core/Aws.h>
#include <aws/core/client/ClientConfiguration.h>
#include <aws/core/utils/memory/AWSMemory.h>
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
    std::string filename = "vtus/" + object_id;

    request.SetBucket(Constants::S3_BUCKET_NAME);
    request.SetKey(filename);

    std::shared_ptr<Aws::IOStream> inputData =
        Aws::MakeShared<Aws::FStream> ("SampleTag", filename.c_str(), std::ios_base::in | std::ios_base::binary);

    if (!*inputData) {
        THROW_ERROR("Unable to read VTU file");
    }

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


static invocation_response lambda_handler( [[maybe_unused]] invocation_request const& req) {
    Aws::SQS::Model::ReceiveMessageRequest request;
    request.SetQueueUrl(Constants::SQS_URL);
    request.SetMaxNumberOfMessages(Constants::SQS_MAX_MESSAGES);
    request.SetWaitTimeSeconds(Constants::SQS_WAIT_TIME_SECONDS);

    const Aws::SQS::Model::ReceiveMessageOutcome outcome = sqsClient->ReceiveMessage(request);
    if (!outcome.IsSuccess()) {
        return invocation_response::failure("Queue polling failed", "SQSError");
    }

    const Aws::Vector<Aws::SQS::Model::Message> &messages = outcome.GetResult().GetMessages();
    for (size_t i { 0 }; i < messages.size(); ++i) {
        Aws::String object_id = messages[i].GetBody();
        MesherConfig config {};

        config.input_filename = Constants::S3_OBJ_PATH;
        config.output_filename = Constants::S3_VTU_PATH;
        config.vtu_format = Constants::VTU_FORMAT;

        IsosurfaceMesher isomesh { config };

        try {
            update_dynamo_table(object_id, "pending");
            download_s3_file(object_id);
            isomesh.run();
            upload_s3_file(object_id);
        }
        catch (const std::exception& e) {
            return invocation_response::failure(e.what(), "LambdaError");
        }
    }

    return invocation_response::success("Success", "application/json");
}


int main() {
    Aws::SDKOptions options;
    Aws::InitAPI(options);

    initialize_clients();

    run_handler(lambda_handler);

    Aws::ShutdownAPI(options);
    return 0;
}
