#include <aws/lambda-runtime/runtime.h>

using namespace aws::lambda_runtime;

static invocation_response lambda_handler(invocation_request const& req) {

}


int main() {
    run_handler(lambda_handler);
    return 0;
}

