#pragma once

#include <crow.h>
#include <string>

namespace xclone::middleware {

struct CorsMiddleware {
    struct context {
        std::string origin_header;
    };

    std::string allowed_origin = "http://localhost:8080";

    static bool ends_with(const std::string& s, const std::string& suffix) {
        return s.size() >= suffix.size() &&
               s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

    static bool is_local_lan_origin(const std::string& origin) {
        if (origin.rfind("http://localhost:", 0) == 0 ||
            origin.rfind("http://127.0.0.1:", 0) == 0 ||
            origin.rfind("http://10.", 0) == 0 ||
            origin.rfind("http://192.168.", 0) == 0 ||
            origin.rfind("http://172.", 0) == 0) {
            return true;
        }
        if (origin.rfind("https://", 0) == 0 &&
            (ends_with(origin, ".pages.dev") || ends_with(origin, ".trycloudflare.com"))) {
            return true;
        }
        return false;
    }

    std::string resolve_origin(const std::string& req_origin) const {
        if (!req_origin.empty() && is_local_lan_origin(req_origin)) {
            return req_origin;
        }
        return allowed_origin;
    }

    void before_handle(crow::request& req, crow::response&, context& ctx) {
        ctx.origin_header = req.get_header_value("Origin");
    }

    void after_handle(crow::request& req, crow::response& res, context&) {
        const std::string origin = req.get_header_value("Origin");
        res.set_header("Access-Control-Allow-Origin", resolve_origin(origin));
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PATCH, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type, Authorization, X-Inspector-Key");
        res.set_header("Access-Control-Max-Age", "86400");
    }
};

}  // namespace xclone::middleware
