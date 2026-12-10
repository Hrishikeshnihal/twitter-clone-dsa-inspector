#pragma once

#include <cstdint>
#include <cstdlib>
#include <string>

namespace xclone::config {

struct ServerConfig {
    std::string bind_address = "127.0.0.1";
    uint16_t port = 8080;
    std::string db_path = "data/xclone.db";
    int64_t session_ttl_seconds = 7 * 24 * 3600;  // 7 days
    std::string allowed_cors_origin = "http://localhost:8080";
    std::string inspector_key;
    std::string web_dir;
    std::string exhibition_host;
    uint16_t discovery_port = 45808;
    bool enable_discovery = true;
    bool dev_logging = true;
    bool seed_demo_data = false;
    bool enable_websockets = true;
    size_t max_request_bytes = 64 * 1024;
    size_t default_page_limit = 20;
    size_t max_page_limit = 50;

    static ServerConfig from_env_and_args(int argc, char* argv[]) {
        ServerConfig cfg;
        if (const char* v = std::getenv("XCLONE_BIND_ADDRESS")) {
            if (*v) cfg.bind_address = v;
        }
        if (const char* v = std::getenv("XCLONE_PORT")) {
            if (*v) cfg.port = static_cast<uint16_t>(std::stoi(v));
        }
        if (const char* v = std::getenv("XCLONE_DB_PATH")) {
            if (*v) cfg.db_path = v;
        }
        if (const char* v = std::getenv("XCLONE_CORS_ORIGIN")) {
            if (*v) cfg.allowed_cors_origin = v;
        }
        if (const char* v = std::getenv("XCLONE_INSPECTOR_KEY")) {
            if (*v) cfg.inspector_key = v;
        }
        if (const char* v = std::getenv("XCLONE_SESSION_TTL")) {
            if (*v) cfg.session_ttl_seconds = std::stoll(v);
        }
        if (const char* v = std::getenv("XCLONE_EXHIBITION_HOST")) {
            if (*v) cfg.exhibition_host = v;
        }

        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--host" && i + 1 < argc) {
                cfg.bind_address = argv[++i];
            } else if (arg == "--port" && i + 1 < argc) {
                cfg.port = static_cast<uint16_t>(std::stoi(argv[++i]));
            } else if (arg == "--db" && i + 1 < argc) {
                cfg.db_path = argv[++i];
            } else if (arg == "--cors-origin" && i + 1 < argc) {
                cfg.allowed_cors_origin = argv[++i];
            } else if (arg == "--inspector-key" && i + 1 < argc) {
                cfg.inspector_key = argv[++i];
            } else if (arg == "--web-dir" && i + 1 < argc) {
                cfg.web_dir = argv[++i];
            } else if (arg == "--exhibition-host" && i + 1 < argc) {
                cfg.exhibition_host = argv[++i];
            } else if (arg == "--discovery-port" && i + 1 < argc) {
                cfg.discovery_port = static_cast<uint16_t>(std::stoi(argv[++i]));
            } else if (arg == "--no-discovery") {
                cfg.enable_discovery = false;
            } else if (arg == "--seed") {
                cfg.seed_demo_data = true;
            } else if (arg == "--quiet") {
                cfg.dev_logging = false;
            }
        }
        return cfg;
    }
};

}  // namespace xclone::config
