#ifndef CONSTANTS_H
#define CONSTANTS_H

#include <string_view>


namespace Constants
{
    constexpr std::string_view OBJ_BUCKET_NAME = "maas-objs"; 
    constexpr std::string_view VTU_BUCKET_NAME = "maas-vtus";
    constexpr std::string_view REGION = "us-east-1";
    constexpr int PRESIGNED_URL_EXPIRY_SEC = 600;
    
    constexpr std::string_view PROJECT_ROOT_DIR = []() constexpr {
        std::string_view file_path = __FILE__;

        auto pos = file_path.rfind("/common/constants.h");
        if (pos != std::string_view::npos) {
            return file_path.substr(0, pos);
        }
        return std::string_view{"./"}; // fallback
    }();

    constexpr int DIMENSIONS = 3;
}

#endif // CONSTANTS_H