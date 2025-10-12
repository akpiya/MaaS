#ifndef CONSTANTS_H
#define CONSTANTS_H
#include <string>

namespace Constants {

const int DIMENSIONS             { 3 };
const std::string VTU_FORMAT     { "RawBinaryCompressed" };

const std::string SQS_URL        { "https://sqs.us-east-1.amazonaws.com/334960984580/meshing-jobs" };
const int SQS_MAX_MESSAGES       { 1 };
const int SQS_WAIT_TIME_SECONDS  { 5 };

const std::string S3_OBJ_PATH    { "/tmp/obj_file" };
const std::string S3_VTU_PATH    { "/tmp/vtu_file" };
const std::string S3_BUCKET_NAME { "maas-334960984580-us-east-1" };

const std::string DYNAMO_TABLE_NAME { "meshing-jobs-status" };

constexpr std::string_view PROJECT_ROOT_DIR = []() constexpr {
    std::string_view file_path = __FILE__;

    auto pos = file_path.rfind("/common/constants.h");
    if (pos != std::string_view::npos) {
        return file_path.substr(0, pos);
    }
    return std::string_view{"./"};
}();

}
#endif