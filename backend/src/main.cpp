#include "api/routes.hpp"
#include "config/server_config.hpp"
#include "database/sqlite_db.hpp"
#include "middleware/cors_middleware.hpp"
#include "middleware/rate_limiter.hpp"
#include "realtime/discovery_responder.hpp"
#include "realtime/ws_hub.hpp"
#include "services/twitter_engine.hpp"

#include <crow.h>
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    const auto cfg = xclone::config::ServerConfig::from_env_and_args(argc, argv);

    xclone::database::SqliteDb db(cfg.db_path);
    std::string err;
    if (!db.open_and_migrate(err)) {
        std::cerr << "Failed to open/migrate SQLite DB (" << cfg.db_path << "): " << err << "\n";
        return 1;
    }

    xclone::services::TwitterEngine engine;
    if (!db.load_into_engine(engine, err)) {
        std::cerr << "Failed to reconstruct C++ DSA engine from SQLite: " << err << "\n";
        return 1;
    }

    xclone::realtime::WsHub ws_hub(db, cfg.inspector_key);
    xclone::middleware::RateLimiter auth_limiter(30, 60);
    xclone::middleware::RateLimiter bench_limiter(30, 60);

    xclone::api::AppContext ctx{cfg, engine, db, ws_hub, auth_limiter, bench_limiter};

    if (cfg.seed_demo_data) {
        xclone::api::seed_demo_data(ctx);
    }

    crow::App<xclone::middleware::CorsMiddleware> app;
    app.get_middleware<xclone::middleware::CorsMiddleware>().allowed_origin = cfg.allowed_cors_origin;

    if (!cfg.dev_logging) {
        app.loglevel(crow::LogLevel::Warning);
    }

    xclone::api::register_routes(app, ctx);

    std::cout << "X-Clone Phase 3 Backend listening on http://" << cfg.bind_address << ":" << cfg.port << "\n";
    if (!cfg.exhibition_host.empty()) {
        std::cout << "Exhibition LAN URL: http://" << cfg.exhibition_host << ":" << cfg.port << "\n";
    }
    std::cout << "SQLite DB: " << cfg.db_path
              << " | Reconstructed users=" << engine.user_count()
              << ", tweets=" << engine.tweet_count() << "\n";

    xclone::realtime::DiscoveryResponder discovery(cfg.discovery_port, cfg.port, cfg.exhibition_host);
    if (cfg.enable_discovery) {
        if (discovery.start()) {
            std::cout << "UDP Local Discovery active on port " << cfg.discovery_port << "\n";
        } else {
            std::cerr << "Warning: UDP Local Discovery could not bind port " << cfg.discovery_port << "\n";
        }
    }

    app.bindaddr(cfg.bind_address).port(cfg.port).multithreaded().run();
    discovery.stop();
    return 0;
}
