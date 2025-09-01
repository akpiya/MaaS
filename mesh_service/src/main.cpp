#include <crow.h>
#include <spdlog/spdlog.h>

int main() 
{
    crow::SimpleApp app;

    CROW_ROUTE(app, "/")([]() {
        return "Hello world";
    });

    spdlog::info("Hello World, Log");
    app.port(8080).multithreaded().run();
}