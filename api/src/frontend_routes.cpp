#include <spdlog/spdlog.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <crow.h>

#include "frontend_routes.h"
#include "constants.h"

void init_frontend_endpoints(crow::SimpleApp& app)
{
    std::string web_build_path { std::string(Constants::PROJECT_ROOT_DIR) + "/web/build" };
    spdlog::info("web_build_path: {}", web_build_path);
    if (std::filesystem::exists(web_build_path)) {
        spdlog::info("Serving static files from: {}", web_build_path);
        
        // Helper function to load file contanent
        auto load_file = [](const std::string& filepath) -> std::string {
            std::ifstream file(filepath, std::ios::binary);
            if (!file) {
                return "";
            }
            std::ostringstream ss;
            ss << file.rdbuf();
            return ss.str();
        };

        // Serve the React app (index.html) for root
        CROW_ROUTE(app, "/")
        ([web_build_path, load_file]() {
            std::string index_path { web_build_path + "/index.html" };
            spdlog::info("web_build_path: {}", web_build_path);
            spdlog::info("index_path: {}", index_path);
            std::string content = load_file(index_path);
            if (content.empty()) {
                return crow::response(404);
            }
            return crow::response(200, "text/html", content);
        });

        // Serve static files (CSS, JS, etc.) - more specific route pattern
        CROW_ROUTE(app, "/static/css/<path>")
        ([web_build_path, load_file](const std::string& path) {
            std::string full_path = web_build_path + "/static/css/" + path;
            std::string content = load_file(full_path);
            if (content.empty()) {
                return crow::response(404);
            }
            return crow::response(200, "text/css", content);
        });
        
        CROW_ROUTE(app, "/static/js/<path>")
        ([web_build_path, load_file](const std::string& path) {
            std::string full_path = web_build_path + "/static/js/" + path;
            std::string content = load_file(full_path);
            if (content.empty()) {
                return crow::response(404);
            }
            return crow::response(200, "application/javascript", content);
        });
    } else {
        spdlog::error("Web build directory not found at: {}", web_build_path);
        
        CROW_ROUTE(app, "/")([]() {
            return "API Server - Web build not found";
        });
    }
}