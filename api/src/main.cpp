#include <crow.h>
#include <spdlog/spdlog.h>
#include <iostream>

#include "frontend_routes.h"
#include "job_routes.h"
#include "kubernetes_routes.h"

int main() 
{
    crow::SimpleApp app;
    init_frontend_endpoints(app);
    init_job_endpoints(app);
    init_kubernetes_endpoints(app);

    spdlog::info("Starting server on port 8080");
    app.port(8080).multithreaded().run();
}
