#pragma once

#include "../config/server_config.hpp"
#include "../database/sqlite_db.hpp"
#include "../middleware/cors_middleware.hpp"
#include "../middleware/rate_limiter.hpp"
#include "../realtime/ws_hub.hpp"
#include "../services/twitter_engine.hpp"

#include <crow.h>

namespace xclone::api {

struct AppContext {
    const config::ServerConfig& config;
    services::TwitterEngine& engine;
    database::SqliteDb& db;
    realtime::WsHub& ws_hub;
    middleware::RateLimiter& auth_limiter;
    middleware::RateLimiter& bench_limiter;
};

void register_routes(crow::App<middleware::CorsMiddleware>& app, AppContext& ctx);
void seed_demo_data(AppContext& ctx);

}  // namespace xclone::api
