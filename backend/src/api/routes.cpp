#include "api/routes.hpp"

#include "security/crypto_service.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace xclone::api {

namespace {

int64_t now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

std::string extract_bearer_token(const crow::request& req) {
    const std::string auth = req.get_header_value("Authorization");
    const std::string prefix = "Bearer ";
    if (auth.size() > prefix.size() && auth.compare(0, prefix.size(), prefix) == 0) {
        return auth.substr(prefix.size());
    }
    return "";
}

bool authenticate_request(const crow::request& req,
                          AppContext& ctx,
                          int64_t& out_user_id,
                          std::string& out_token_hash) {
    const std::string token = extract_bearer_token(req);
    if (token.empty()) return false;
    if (!security::CryptoService::sha256_hex(token, out_token_hash)) return false;
    return ctx.db.validate_session(out_token_hash, now_ms(), out_user_id);
}

bool authorize_inspector(const crow::request& req, AppContext& ctx) {
    return !ctx.config.inspector_key.empty() &&
           req.get_header_value("X-Inspector-Key") == ctx.config.inspector_key;
}

crow::response json_error(int code, const std::string& message) {
    crow::json::wvalue res;
    res["error"] = message;
    res["status"] = code;
    return crow::response(code, res);
}

crow::json::wvalue user_to_json(const models::UserRecord& u, bool include_email = false) {
    crow::json::wvalue j;
    j["id"] = u.id;
    j["handle"] = u.handle;
    j["display_name"] = u.display_name;
    if (include_email) {
        j["email"] = u.email;
    }
    j["bio"] = u.bio;
    j["verified"] = u.verified;
    j["followers_count"] = u.followers_count;
    j["following_count"] = u.following_count;
    j["created_at_ms"] = u.created_at_ms;
    return j;
}

crow::json::wvalue tweet_to_json(const models::TweetRecord& t,
                                 const services::TwitterEngine& engine,
                                 int64_t viewer_id) {
    crow::json::wvalue j;
    j["id"] = t.id;
    j["author_id"] = t.author_id;
    j["author_handle"] = t.author_handle;
    j["author_name"] = t.author_name;
    j["author_verified"] = t.author_verified;
    j["body"] = t.body;
    j["media_label"] = t.media_label;
    j["created_at_ms"] = t.created_at_ms;
    j["reply_count"] = t.reply_count;
    j["repost_count"] = t.repost_count;
    j["like_count"] = t.like_count;
    j["view_count"] = t.view_count;
    j["is_liked"] = viewer_id > 0 ? engine.has_liked(viewer_id, t.id) : false;
    j["is_reposted"] = viewer_id > 0 ? engine.has_reposted(viewer_id, t.id) : false;
    j["is_bookmarked"] = viewer_id > 0 ? engine.has_bookmarked(viewer_id, t.id) : false;
    return j;
}

crow::json::wvalue reply_to_json(const models::ReplyRecord& r) {
    crow::json::wvalue j;
    j["id"] = r.id;
    j["parent_tweet_id"] = r.parent_tweet_id;
    j["parent_reply_id"] = r.parent_reply_id;
    j["author_id"] = r.author_id;
    j["author_handle"] = r.author_handle;
    j["body"] = r.body;
    j["created_at_ms"] = r.created_at_ms;
    return j;
}

crow::json::wvalue dsa_event_to_json(const instrumentation::DsaEvent& ev) {
    crow::json::wvalue j;
    j["seq"] = ev.seq;
    j["syllabus_unit"] = ev.syllabus_unit;
    j["structure_name"] = ev.structure_name;
    j["operation"] = ev.operation;
    j["algorithm"] = ev.algorithm;
    j["nodes_visited"] = ev.nodes_visited;
    j["comparisons"] = ev.comparisons;
    j["swaps"] = ev.swaps;
    j["pointer_changes"] = ev.pointer_changes;
    j["hash_collisions"] = ev.hash_collisions;
    j["structure_size"] = ev.structure_size;
    j["duration_ns"] = ev.duration_ns;
    j["time_complexity"] = ev.time_complexity;
    j["space_complexity"] = ev.space_complexity;
    j["snapshot_before"] = ev.snapshot_before;
    j["snapshot_after"] = ev.snapshot_after;
    j["summary"] = ev.summary;
    j["operation_id"] = ev.operation_id;
    j["user_action"] = ev.user_action;
    j["sanitized_input"] = ev.sanitized_input;
    j["steps_json"] = ev.steps_json;
    j["state_before_json"] = ev.state_before_json;
    j["state_after_json"] = ev.state_after_json;
    j["result_summary"] = ev.result_summary;
    j["plain_explanation"] = ev.plain_explanation;
    j["is_interactive"] = ev.is_interactive;
    j["queue_position"] = ev.queue_position;
    j["stack_size"] = ev.stack_size;
    j["tree_traversal_order"] = ev.tree_traversal_order;
    j["actor_handle"] = ev.actor_handle;
    return j;
}

std::vector<std::string> extract_tags_helper(const std::string& body) {
    std::vector<std::string> tags;
    for (size_t i = 0; i < body.size(); ++i) {
        if (body[i] == '#') {
            size_t j = i + 1;
            std::string tag;
            while (j < body.size() &&
                   (std::isalnum(static_cast<unsigned char>(body[j])) || body[j] == '_')) {
                tag.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(body[j]))));
                ++j;
            }
            if (!tag.empty() && std::find(tags.begin(), tags.end(), tag) == tags.end()) {
                tags.push_back(tag);
            }
            i = j;
        }
    }
    return tags;
}

void flush_pending_notifications(AppContext& ctx) {
    models::NotificationRecord notif;
    while (ctx.engine.process_next_notification(notif)) {
        std::string nerr;
        if (ctx.db.insert_notification(notif, nerr)) {
            crow::json::wvalue ws_msg;
            ws_msg["event"] = "notification_created";
            ws_msg["id"] = notif.id;
            ws_msg["actor_handle"] = notif.actor_handle;
            ws_msg["kind"] = static_cast<int>(notif.kind);
            ws_msg["target_tweet_id"] = notif.target_tweet_id;
            ctx.ws_hub.send_user_notification(notif.recipient_user_id, ws_msg.dump());
        }
    }
}

class ScopedActorGuard {
public:
    ScopedActorGuard(const crow::request& req, AppContext& ctx) {
        int64_t uid = 0;
        std::string th;
        models::UserRecord u;
        if (authenticate_request(req, ctx, uid, th) && ctx.engine.find_user_by_id(uid, u)) {
            instrumentation::InstrumentationRecorder::set_thread_actor_handle(u.handle);
            active_ = true;
        }
    }
    ~ScopedActorGuard() {
        if (active_) {
            instrumentation::InstrumentationRecorder::clear_thread_actor_handle();
        }
    }
private:
    bool active_ = false;
};

class ScopedDsaTransaction {
public:
    explicit ScopedDsaTransaction(AppContext& ctx) : ctx_(ctx) {
        ctx_.engine.begin_dsa_tx();
    }

    ~ScopedDsaTransaction() {
        if (!committed_) {
            ctx_.engine.rollback_dsa_tx();
        }
    }

    void commit() {
        if (committed_) return;
        committed_ = true;
        ctx_.engine.commit_dsa_tx();
    }

private:
    AppContext& ctx_;
    bool committed_ = false;
};

void broadcast_latest_dsa_event(AppContext&) {
    // Handled asynchronously via ScopedDsaTransaction + WsHub::enqueue_dsa_broadcast.
}

std::pair<size_t, size_t> parse_pagination(const crow::request& req, const config::ServerConfig& cfg) {
    size_t offset = 0;
    size_t limit = cfg.default_page_limit;
    if (const char* o = req.url_params.get("offset")) {
        offset = static_cast<size_t>(std::max(0, std::atoi(o)));
    }
    if (const char* l = req.url_params.get("limit")) {
        const int parsed = std::atoi(l);
        if (parsed > 0) {
            limit = std::min(static_cast<size_t>(parsed), cfg.max_page_limit);
        }
    }
    return {offset, limit};
}

}  // namespace

void seed_demo_data(AppContext& ctx) {
    if (ctx.engine.user_count() > 0) {
        return;  // Never overwrite or duplicate existing persisted data.
    }

    const int64_t t0 = now_ms() - 3600LL * 1000LL;
    auto create_seeded_user = [&](const std::string& handle,
                                  const std::string& name,
                                  const std::string& email,
                                  const std::string& bio,
                                  bool verified) -> int64_t {
        std::string argon_hash;
        if (!security::CryptoService::hash_password_argon2id("Exhibition#2026", argon_hash)) {
            return 0;
        }
        models::UserRecord u;
        std::string err;
        if (!ctx.engine.register_user(handle, name, email, argon_hash, bio, verified, u, err)) {
            return 0;
        }
        u.created_at_ms = t0;
        if (!ctx.db.insert_user_with_credentials(u, argon_hash, err)) {
            return 0;
        }
        return u.id;
    };

    const int64_t ada = create_seeded_user(
        "ada_lovelace", "Ada Lovelace", "ada@zeal.edu",
        "Analytical Engine architect • Zeal DSA Exhibition", true);
    const int64_t alan = create_seeded_user(
        "alan_turing", "Alan Turing", "alan@zeal.edu",
        "Computability & Priority Queue timeline ranking", true);
    const int64_t grace = create_seeded_user(
        "grace_hopper", "Grace Hopper", "grace@zeal.edu",
        "Compilers, Singly Linked Lists, and Systems", true);

    if (ada > 0 && alan > 0 && grace > 0) {
        std::string err;
        models::TweetRecord tw1, tw2, tw3;
        if (ctx.engine.create_tweet(ada, "Welcome to our #CPP #DataStructures exhibition at Zeal College!", "", t0 + 1000, tw1, err)) {
            ctx.db.insert_tweet(tw1, extract_tags_helper(tw1.body), err);
        }
        if (ctx.engine.create_tweet(alan, "SortedPriorityQueue ranks For You posts using recency and engagement. #Algorithms", "", t0 + 2000, tw2, err)) {
            ctx.db.insert_tweet(tw2, extract_tags_helper(tw2.body), err);
        }
        if (ctx.engine.create_tweet(grace, "DoublyLinkedList + HashTableChaining gives O(1) tweet delete & undo! #CPP", "", t0 + 3000, tw3, err)) {
            ctx.db.insert_tweet(tw3, extract_tags_helper(tw3.body), err);
        }
        if (ctx.engine.follow_user(ada, alan, t0 + 4000, err)) {
            ctx.db.insert_follow(ada, alan, t0 + 4000, err);
        }
        if (ctx.engine.follow_user(alan, grace, t0 + 5000, err)) {
            ctx.db.insert_follow(alan, grace, t0 + 5000, err);
        }
        flush_pending_notifications(ctx);
    }
}

void register_routes(crow::App<middleware::CorsMiddleware>& app, AppContext& ctx) {
    ctx.engine.set_dsa_event_listener([&ctx](const instrumentation::DsaEvent& ev) {
        crow::json::wvalue ws_msg;
        ws_msg["event"] = "dsa_operation";
        ws_msg["data"] = dsa_event_to_json(ev);
        ctx.ws_hub.enqueue_dsa_broadcast(ws_msg.dump());
    });
    // --- Health ---
    CROW_ROUTE(app, "/health").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req) {
        crow::json::wvalue res;
        res["status"] = ctx.db.is_open() ? "ok" : "degraded";
        res["database_ready"] = ctx.db.is_open();
        res["engine_ready"] = true;
        res["users"] = ctx.engine.user_count();
        res["tweets"] = ctx.engine.tweet_count();
        res["service"] = "xclone-zeal-exhibition";
        res["project"] = "Twitter/X Clone & Live C++ DSA Inspector";
        res["college"] = "Zeal College of Engineering and Research, Pune";
        res["bind_address"] = ctx.config.bind_address;
        res["port"] = ctx.config.port;
        res["discovery_port"] = ctx.config.enable_discovery ? ctx.config.discovery_port : 0;
        std::string host_header = req.get_header_value("Host");
        std::string exhibition_url;
        if (!ctx.config.exhibition_host.empty()) {
            exhibition_url = "http://" + ctx.config.exhibition_host + ":" + std::to_string(ctx.config.port);
        } else if (!host_header.empty()) {
            exhibition_url = "http://" + host_header;
        } else {
            exhibition_url = "http://127.0.0.1:" + std::to_string(ctx.config.port);
        }
        res["exhibition_url"] = exhibition_url;
        return crow::response(200, res);
    });

    // --- Authentication ---
    CROW_ROUTE(app, "/api/v1/auth/register").methods(crow::HTTPMethod::Post)
    ([&](const crow::request& req) {
        if (!ctx.auth_limiter.allow(req.remote_ip_address)) {
            return json_error(429, "Too many authentication requests. Try again later.");
        }
        if (req.body.size() > ctx.config.max_request_bytes) {
            return json_error(413, "Request payload too large.");
        }
        auto body = crow::json::load(req.body);
        if (!body || !body.has("handle") || !body.has("display_name") ||
            !body.has("email") || !body.has("password")) {
            return json_error(400, "Missing required fields: handle, display_name, email, password.");
        }

        const std::string handle = body["handle"].s();
        const std::string display_name = body["display_name"].s();
        const std::string email = body["email"].s();
        const std::string password = body["password"].s();
        const std::string bio = body.has("bio") ? std::string(body["bio"].s()) : "";

        if (password.size() < 8) {
            return json_error(400, "Password must be at least 8 characters.");
        }
        if (email.find('@') == std::string::npos) {
            return json_error(400, "Invalid email address.");
        }

        models::UserRecord existing;
        if (ctx.engine.find_user_by_email(email, existing)) {
            return json_error(409, "Email is already registered.");
        }

        std::string argon_hash;
        if (!security::CryptoService::hash_password_argon2id(password, argon_hash)) {
            return json_error(500, "Password hashing failed.");
        }

        models::UserRecord created;
        std::string err;
        if (!ctx.engine.register_user(handle, display_name, email, argon_hash, bio, false, created, err)) {
            return json_error(409, err);
        }
        created.created_at_ms = now_ms();

        if (!ctx.db.insert_user_with_credentials(created, argon_hash, err)) {
            return json_error(500, "Failed to persist user account.");
        }

        std::string raw_token, token_hash;
        if (!security::CryptoService::generate_session_token(raw_token) ||
            !security::CryptoService::sha256_hex(raw_token, token_hash)) {
            return json_error(500, "Failed to generate session token.");
        }
        const int64_t created_at = now_ms();
        const int64_t expires_at = created_at + ctx.config.session_ttl_seconds * 1000LL;
        if (!ctx.db.create_session(token_hash, created.id, created_at, expires_at, err)) {
            return json_error(500, "Failed to persist session.");
        }

        crow::json::wvalue res;
        res["token"] = raw_token;
        res["expires_at_ms"] = expires_at;
        res["user"] = user_to_json(created, true);
        return crow::response(201, res);
    });

    CROW_ROUTE(app, "/api/v1/auth/login").methods(crow::HTTPMethod::Post)
    ([&](const crow::request& req) {
        if (!ctx.auth_limiter.allow(req.remote_ip_address)) {
            return json_error(429, "Too many login attempts. Try again later.");
        }
        auto body = crow::json::load(req.body);
        if (!body || !body.has("email") || !body.has("password")) {
            return json_error(400, "Email and password are required.");
        }

        const std::string email = body["email"].s();
        const std::string password = body["password"].s();

        models::UserRecord user;
        if (!ctx.engine.find_user_by_email(email, user) ||
            !security::CryptoService::verify_password_argon2id(password, user.password_hash)) {
            // Generic invalid-credentials response to prevent account enumeration.
            return json_error(401, "Invalid email or password.");
        }

        std::string raw_token, token_hash, err;
        if (!security::CryptoService::generate_session_token(raw_token) ||
            !security::CryptoService::sha256_hex(raw_token, token_hash)) {
            return json_error(500, "Failed to generate session token.");
        }

        const int64_t created_at = now_ms();
        const int64_t expires_at = created_at + ctx.config.session_ttl_seconds * 1000LL;
        if (!ctx.db.create_session(token_hash, user.id, created_at, expires_at, err)) {
            return json_error(500, "Failed to persist session.");
        }

        crow::json::wvalue res;
        res["token"] = raw_token;
        res["expires_at_ms"] = expires_at;
        res["user"] = user_to_json(user, true);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/auth/logout").methods(crow::HTTPMethod::Post)
    ([&](const crow::request& req) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        ctx.db.revoke_session(token_hash);
        crow::json::wvalue res;
        res["logged_out"] = true;
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/auth/me").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        models::UserRecord user;
        if (!ctx.engine.find_user_by_id(user_id, user)) {
            return json_error(404, "User not found.");
        }
        crow::json::wvalue res;
        res["user"] = user_to_json(user, true);
        return crow::response(200, res);
    });

    // --- Users & Profiles ---
    CROW_ROUTE(app, "/api/v1/users/me").methods(crow::HTTPMethod::Patch)
    ([&](const crow::request& req) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        auto body = crow::json::load(req.body);
        if (!body || !body.has("display_name")) {
            return json_error(400, "display_name is required.");
        }
        const std::string display_name = body["display_name"].s();
        const std::string bio = body.has("bio") ? std::string(body["bio"].s()) : "";

        models::UserRecord updated;
        std::string err;
        if (!ctx.db.update_user_profile(user_id, display_name, bio, err) ||
            !ctx.engine.update_user_profile(user_id, display_name, bio, updated, err)) {
            return json_error(400, err);
        }
        crow::json::wvalue res;
        res["user"] = user_to_json(updated, true);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/users/<string>").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req, const std::string& username) {
        int64_t viewer_id = 0;
        std::string token_hash;
        (void)authenticate_request(req, ctx, viewer_id, token_hash);

        models::UserRecord user;
        if (!ctx.engine.find_user_by_handle(username, user)) {
            return json_error(404, "User not found.");
        }
        auto j = user_to_json(user, false);
        bool is_following = false;
        if (viewer_id > 0) {
            const auto following = ctx.engine.get_following(viewer_id);
            for (const auto& f : following) {
                if (f.id == user.id) {
                    is_following = true;
                    break;
                }
            }
        }
        j["is_following"] = is_following;
        crow::json::wvalue res;
        res["user"] = std::move(j);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/users/<string>/posts").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req, const std::string& username) {
        int64_t viewer_id = 0;
        std::string token_hash;
        (void)authenticate_request(req, ctx, viewer_id, token_hash);

        models::UserRecord user;
        if (!ctx.engine.find_user_by_handle(username, user)) {
            return json_error(404, "User not found.");
        }
        const auto all = ctx.engine.get_chronological_timeline();
        crow::json::wvalue::list arr;
        for (const auto& t : all) {
            if (t.author_id == user.id) {
                arr.push_back(tweet_to_json(t, ctx.engine, viewer_id));
            }
        }
        crow::json::wvalue res;
        res["tweets"] = std::move(arr);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/users/<string>/followers").methods(crow::HTTPMethod::Get)
    ([&](const std::string& username) {
        models::UserRecord user;
        if (!ctx.engine.find_user_by_handle(username, user)) {
            return json_error(404, "User not found.");
        }
        const auto followers = ctx.engine.get_followers(user.id);
        crow::json::wvalue::list arr;
        for (const auto& u : followers) arr.push_back(user_to_json(u, false));
        crow::json::wvalue res;
        res["users"] = std::move(arr);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/users/<string>/following").methods(crow::HTTPMethod::Get)
    ([&](const std::string& username) {
        models::UserRecord user;
        if (!ctx.engine.find_user_by_handle(username, user)) {
            return json_error(404, "User not found.");
        }
        const auto following = ctx.engine.get_following(user.id);
        crow::json::wvalue::list arr;
        for (const auto& u : following) arr.push_back(user_to_json(u, false));
        crow::json::wvalue res;
        res["users"] = std::move(arr);
        return crow::response(200, res);
    });

    // --- Tweets ---
    CROW_ROUTE(app, "/api/v1/tweets").methods(crow::HTTPMethod::Post)
    ([&](const crow::request& req) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        auto body = crow::json::load(req.body);
        if (!body || !body.has("body") || body["body"].t() != crow::json::type::String) {
            return json_error(400, "String field 'body' is required.");
        }
        const std::string text = body["body"].s();
        const std::string media_label =
            (body.has("media_label") && body["media_label"].t() == crow::json::type::String)
                ? std::string(body["media_label"].s())
                : "";

        models::TweetRecord created;
        std::string err;
        ScopedDsaTransaction dsa_tx(ctx);
        if (!ctx.engine.create_tweet(user_id, text, media_label, now_ms(), created, err)) {
            return json_error(400, err);
        }

        // Coordinated persistence: rollback in-memory tweet if SQLite write fails.
        if (!ctx.db.insert_tweet(created, extract_tags_helper(created.body), err)) {
            std::string rb_err;
            ctx.engine.delete_tweet(user_id, created.id, rb_err);
            return json_error(500, "Database error persisting tweet.");
        }
        dsa_tx.commit();

        crow::json::wvalue ws_msg;
        ws_msg["event"] = "tweet_created";
        ws_msg["tweet"] = tweet_to_json(created, ctx.engine, 0);
        ctx.ws_hub.broadcast_timeline_event(ws_msg.dump());
        broadcast_latest_dsa_event(ctx);

        crow::json::wvalue res;
        res["tweet"] = tweet_to_json(created, ctx.engine, user_id);
        return crow::response(201, res);
    });

    CROW_ROUTE(app, "/api/v1/tweets/undo-delete").methods(crow::HTTPMethod::Post)
    ([&](const crow::request& req) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        models::TweetRecord restored;
        std::string err;
        ScopedActorGuard actor_guard(req, ctx);
        ScopedDsaTransaction dsa_tx(ctx);
        if (!ctx.engine.undo_last_delete(user_id, restored, err)) {
            return json_error(404, err);
        }
        if (!ctx.db.restore_tweet(restored.id, user_id, err)) {
            std::string rb_err;
            ctx.engine.delete_tweet(user_id, restored.id, rb_err);
            return json_error(500, "Database error restoring tweet.");
        }
        dsa_tx.commit();

        crow::json::wvalue ws_msg;
        ws_msg["event"] = "tweet_created";
        ws_msg["tweet"] = tweet_to_json(restored, ctx.engine, 0);
        ctx.ws_hub.broadcast_timeline_event(ws_msg.dump());
        broadcast_latest_dsa_event(ctx);

        crow::json::wvalue res;
        res["tweet"] = tweet_to_json(restored, ctx.engine, user_id);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/tweets/<int>").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req, int64_t tweet_id) {
        int64_t viewer_id = 0;
        std::string token_hash;
        (void)authenticate_request(req, ctx, viewer_id, token_hash);

        models::TweetRecord tweet;
        if (!ctx.engine.get_tweet_by_id(tweet_id, tweet)) {
            return json_error(404, "Tweet not found.");
        }
        crow::json::wvalue res;
        res["tweet"] = tweet_to_json(tweet, ctx.engine, viewer_id);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/tweets/<int>").methods(crow::HTTPMethod::Delete)
    ([&](const crow::request& req, int64_t tweet_id) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        models::TweetRecord existing;
        if (!ctx.engine.get_tweet_by_id(tweet_id, existing)) {
            return json_error(404, "Tweet not found.");
        }
        if (existing.author_id != user_id) {
            return json_error(403, "Forbidden: cannot delete another user's tweet.");
        }

        std::string err;
        ScopedDsaTransaction dsa_tx(ctx);
        ScopedActorGuard actor_guard(req, ctx);
        if (!ctx.db.mark_tweet_deleted(tweet_id, user_id, now_ms(), err)) {
            return json_error(500, "Database error deleting tweet.");
        }
        if (!ctx.engine.delete_tweet(user_id, tweet_id, err)) {
            return json_error(400, err);
        }
        dsa_tx.commit();

        crow::json::wvalue ws_msg;
        ws_msg["event"] = "tweet_deleted";
        ws_msg["tweet_id"] = tweet_id;
        ctx.ws_hub.broadcast_timeline_event(ws_msg.dump());
        broadcast_latest_dsa_event(ctx);

        crow::json::wvalue res;
        res["deleted"] = true;
        res["tweet_id"] = tweet_id;
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/tweets/<int>/like").methods(crow::HTTPMethod::Post, crow::HTTPMethod::Delete)
    ([&](const crow::request& req, int64_t tweet_id) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        std::string err;
        const int64_t ts = now_ms();
        ScopedActorGuard actor_guard(req, ctx);
        ScopedDsaTransaction dsa_tx(ctx);
        if (req.method == crow::HTTPMethod::Post) {
            if (!ctx.engine.like_tweet(user_id, tweet_id, ts, err)) {
                return json_error(409, err);
            }
            if (!ctx.db.insert_like(user_id, tweet_id, ts, err)) {
                std::string rb;
                ctx.engine.unlike_tweet(user_id, tweet_id, rb);
                return json_error(500, "Database error saving like.");
            }
            dsa_tx.commit();
            flush_pending_notifications(ctx);
        } else {
            if (!ctx.engine.unlike_tweet(user_id, tweet_id, err)) {
                return json_error(404, err);
            }
            ctx.db.delete_like(user_id, tweet_id, err);
            dsa_tx.commit();
        }

        models::TweetRecord updated;
        ctx.engine.get_tweet_by_id(tweet_id, updated);
        crow::json::wvalue ws_msg;
        ws_msg["event"] = "like_changed";
        ws_msg["tweet_id"] = tweet_id;
        ws_msg["like_count"] = updated.like_count;
        ctx.ws_hub.broadcast_timeline_event(ws_msg.dump());

        crow::json::wvalue res;
        res["tweet"] = tweet_to_json(updated, ctx.engine, user_id);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/tweets/<int>/repost").methods(crow::HTTPMethod::Post, crow::HTTPMethod::Delete)
    ([&](const crow::request& req, int64_t tweet_id) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        std::string err;
        const int64_t ts = now_ms();
        if (req.method == crow::HTTPMethod::Post) {
            if (!ctx.engine.repost_tweet(user_id, tweet_id, ts, err)) {
                return json_error(409, err);
            }
            if (!ctx.db.insert_repost(user_id, tweet_id, ts, err)) {
                std::string rb;
                ctx.engine.unrepost_tweet(user_id, tweet_id, rb);
                return json_error(500, "Database error saving repost.");
            }
            flush_pending_notifications(ctx);
        } else {
            if (!ctx.engine.unrepost_tweet(user_id, tweet_id, err)) {
                return json_error(404, err);
            }
            ctx.db.delete_repost(user_id, tweet_id, err);
        }
        models::TweetRecord updated;
        ctx.engine.get_tweet_by_id(tweet_id, updated);
        crow::json::wvalue res;
        res["tweet"] = tweet_to_json(updated, ctx.engine, user_id);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/tweets/<int>/bookmark").methods(crow::HTTPMethod::Post, crow::HTTPMethod::Delete)
    ([&](const crow::request& req, int64_t tweet_id) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        std::string err;
        if (req.method == crow::HTTPMethod::Post) {
            if (!ctx.engine.bookmark_tweet(user_id, tweet_id, err)) {
                return json_error(409, err);
            }
            if (!ctx.db.insert_bookmark(user_id, tweet_id, now_ms(), err)) {
                std::string rb;
                ctx.engine.unbookmark_tweet(user_id, tweet_id, rb);
                return json_error(500, "Database error saving bookmark.");
            }
        } else {
            if (!ctx.engine.unbookmark_tweet(user_id, tweet_id, err)) {
                return json_error(404, err);
            }
            ctx.db.delete_bookmark(user_id, tweet_id, err);
        }
        models::TweetRecord updated;
        ctx.engine.get_tweet_by_id(tweet_id, updated);
        crow::json::wvalue res;
        res["tweet"] = tweet_to_json(updated, ctx.engine, user_id);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/tweets/<int>/replies").methods(crow::HTTPMethod::Post, crow::HTTPMethod::Get)
    ([&](const crow::request& req, int64_t tweet_id) {
        if (req.method == crow::HTTPMethod::Get) {
            const auto replies = ctx.engine.get_replies_for_tweet(tweet_id);
            crow::json::wvalue::list arr;
            for (const auto& r : replies) arr.push_back(reply_to_json(r));
            crow::json::wvalue res;
            res["replies"] = std::move(arr);
            return crow::response(200, res);
        }

        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        auto body = crow::json::load(req.body);
        if (!body || !body.has("body") || body["body"].t() != crow::json::type::String) {
            return json_error(400, "String field 'body' is required.");
        }
        const int64_t parent_reply_id = body.has("parent_reply_id") ? body["parent_reply_id"].i() : 0;

        models::ReplyRecord created;
        std::string err;
        if (!ctx.engine.add_reply(user_id, tweet_id, parent_reply_id, body["body"].s(), now_ms(), created, err)) {
            return json_error(400, err);
        }
        if (!ctx.db.insert_reply(created, err)) {
            return json_error(500, "Database error persisting reply.");
        }
        flush_pending_notifications(ctx);

        crow::json::wvalue ws_msg;
        ws_msg["event"] = "reply_added";
        ws_msg["tweet_id"] = tweet_id;
        ws_msg["reply"] = reply_to_json(created);
        ctx.ws_hub.broadcast_timeline_event(ws_msg.dump());

        crow::json::wvalue res;
        res["reply"] = reply_to_json(created);
        return crow::response(201, res);
    });

    // --- Feeds ---
    CROW_ROUTE(app, "/api/v1/feed/for-you").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req) {
        int64_t viewer_id = 0;
        std::string token_hash;
        (void)authenticate_request(req, ctx, viewer_id, token_hash);

        const auto [offset, limit] = parse_pagination(req, ctx.config);
        const auto ranked = ctx.engine.get_for_you_timeline(now_ms());
        crow::json::wvalue::list arr;
        for (size_t i = offset; i < ranked.size() && arr.size() < limit; ++i) {
            auto j = tweet_to_json(ranked[i].tweet, ctx.engine, viewer_id);
            j["ranking_score"] = ranked[i].score;
            arr.push_back(std::move(j));
        }
        crow::json::wvalue res;
        res["tweets"] = std::move(arr);
        res["total"] = ranked.size();
        res["offset"] = offset;
        res["limit"] = limit;
        res["formula"] = "1.0*recency_decay + 2.0*likes + 3.0*reposts + 2.5*replies";
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/feed/following").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        const auto [offset, limit] = parse_pagination(req, ctx.config);
        const auto tweets = ctx.engine.get_following_timeline(user_id);
        crow::json::wvalue::list arr;
        for (size_t i = offset; i < tweets.size() && arr.size() < limit; ++i) {
            arr.push_back(tweet_to_json(tweets[i], ctx.engine, user_id));
        }
        crow::json::wvalue res;
        res["tweets"] = std::move(arr);
        res["total"] = tweets.size();
        res["offset"] = offset;
        res["limit"] = limit;
        return crow::response(200, res);
    });

    // --- Search & Explore ---
    CROW_ROUTE(app, "/api/v1/search/users").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req) {
        ScopedActorGuard actor_guard(req, ctx);
        const char* q = req.url_params.get("q");
        if (!q || !*q) return json_error(400, "Query parameter 'q' is required.");

        models::UserRecord user;
        dsa::SearchResult metrics;
        const bool found = ctx.engine.search_user_exact_binary(q, user, &metrics);
        crow::json::wvalue res;
        res["found"] = found;
        res["comparisons"] = metrics.comparisons;
        res["duration_ns"] = metrics.duration_ns;
        if (found) {
            res["user"] = user_to_json(user, false);
        }
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/search/tweets").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req) {
        ScopedActorGuard actor_guard(req, ctx);
        int64_t viewer_id = 0;
        std::string token_hash;
        (void)authenticate_request(req, ctx, viewer_id, token_hash);

        const char* q = req.url_params.get("q");
        if (!q || !*q) return json_error(400, "Query parameter 'q' is required.");
        if (viewer_id > 0) {
            ctx.engine.record_search_history(viewer_id, q);
        }

        dsa::SearchResult metrics;
        const auto matches = ctx.engine.search_tweets_linear(q, &metrics);
        crow::json::wvalue::list arr;
        for (const auto& t : matches) arr.push_back(tweet_to_json(t, ctx.engine, viewer_id));

        crow::json::wvalue res;
        res["tweets"] = std::move(arr);
        res["comparisons"] = metrics.comparisons;
        res["duration_ns"] = metrics.duration_ns;
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/search/suggestions").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req) {
        ScopedActorGuard actor_guard(req, ctx);
        const char* q = req.url_params.get("q");
        const std::string prefix = q ? std::string(q) : "";
        const auto handles = ctx.engine.suggest_usernames_bst(prefix, 10);
        crow::json::wvalue::list arr;
        for (const auto& h : handles) arr.push_back(h);
        crow::json::wvalue res;
        res["suggestions"] = std::move(arr);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/trending").methods(crow::HTTPMethod::Get)
    ([&]() {
        const auto trends = ctx.engine.get_trending_hashtags(now_ms());
        crow::json::wvalue::list arr;
        for (const auto& t : trends) {
            crow::json::wvalue item;
            item["tag"] = t.tag;
            item["count"] = t.count;
            item["score"] = t.score;
            arr.push_back(std::move(item));
        }
        crow::json::wvalue res;
        res["trends"] = std::move(arr);
        return crow::response(200, res);
    });

    // --- Followers & Recommendations ---
    CROW_ROUTE(app, "/api/v1/users/<string>/follow").methods(crow::HTTPMethod::Post, crow::HTTPMethod::Delete)
    ([&](const crow::request& req, const std::string& username) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        models::UserRecord target;
        if (!ctx.engine.find_user_by_handle(username, target)) {
            return json_error(404, "Target user not found.");
        }
        std::string err;
        const int64_t ts = now_ms();
        ScopedActorGuard actor_guard(req, ctx);
        ScopedDsaTransaction dsa_tx(ctx);
        if (req.method == crow::HTTPMethod::Post) {
            if (!ctx.engine.follow_user(user_id, target.id, ts, err)) {
                return json_error(400, err);
            }
            if (!ctx.db.insert_follow(user_id, target.id, ts, err)) {
                std::string rb;
                ctx.engine.unfollow_user(user_id, target.id, rb);
                return json_error(500, "Database error saving follow.");
            }
            dsa_tx.commit();
            flush_pending_notifications(ctx);
        } else {
            if (!ctx.engine.unfollow_user(user_id, target.id, err)) {
                return json_error(404, err);
            }
            ctx.db.delete_follow(user_id, target.id, err);
            dsa_tx.commit();
        }
        crow::json::wvalue res;
        res["following"] = (req.method == crow::HTTPMethod::Post);
        res["target_handle"] = target.handle;
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/recommendations/users").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        const auto recs = ctx.engine.get_account_recommendations(user_id, 5);
        crow::json::wvalue::list arr;
        for (const auto& r : recs) {
            auto j = user_to_json(r.user, false);
            j["mutual_connections"] = r.mutual_connections;
            arr.push_back(std::move(j));
        }
        crow::json::wvalue res;
        res["recommendations"] = std::move(arr);
        return crow::response(200, res);
    });

    // --- Notifications ---
    CROW_ROUTE(app, "/api/v1/notifications").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        const auto list = ctx.engine.get_user_notifications(user_id);
        crow::json::wvalue::list arr;
        for (const auto& n : list) {
            crow::json::wvalue j;
            j["id"] = n.id;
            j["actor_handle"] = n.actor_handle;
            j["kind"] = static_cast<int>(n.kind);
            j["target_tweet_id"] = n.target_tweet_id;
            j["excerpt"] = n.excerpt;
            j["created_at_ms"] = n.created_at_ms;
            j["is_mention"] = n.is_mention;
            j["is_read"] = n.is_read;
            arr.push_back(std::move(j));
        }
        crow::json::wvalue res;
        res["notifications"] = std::move(arr);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/notifications/<int>/read").methods(crow::HTTPMethod::Patch)
    ([&](const crow::request& req, int64_t notif_id) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        if (!ctx.engine.mark_notification_read(user_id, notif_id)) {
            return json_error(404, "Notification not found.");
        }
        std::string err;
        ctx.db.mark_notification_read(user_id, notif_id, err);
        crow::json::wvalue res;
        res["read"] = true;
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/notifications/read-all").methods(crow::HTTPMethod::Post)
    ([&](const crow::request& req) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        const size_t updated = ctx.engine.mark_all_notifications_read(user_id);
        std::string err;
        ctx.db.mark_all_notifications_read(user_id, err);
        crow::json::wvalue res;
        res["marked_read"] = updated;
        return crow::response(200, res);
    });

    // --- Bookmarks ---
    CROW_ROUTE(app, "/api/v1/bookmarks").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        const auto bms = ctx.engine.get_user_bookmarks(user_id);
        crow::json::wvalue::list arr;
        for (const auto& t : bms) arr.push_back(tweet_to_json(t, ctx.engine, user_id));
        crow::json::wvalue res;
        res["bookmarks"] = std::move(arr);
        return crow::response(200, res);
    });

    // --- Direct Messages ---
    CROW_ROUTE(app, "/api/v1/conversations").methods(crow::HTTPMethod::Get, crow::HTTPMethod::Post)
    ([&](const crow::request& req) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        if (req.method == crow::HTTPMethod::Get) {
            std::vector<std::pair<int64_t, int64_t>> convs;
            std::string err;
            ctx.db.get_user_conversations(user_id, convs, err);
            crow::json::wvalue::list arr;
            for (const auto& cp : convs) {
                models::UserRecord peer;
                if (ctx.engine.find_user_by_id(cp.second, peer)) {
                    crow::json::wvalue j;
                    j["id"] = cp.first;
                    j["peer"] = user_to_json(peer, false);
                    arr.push_back(std::move(j));
                }
            }
            crow::json::wvalue res;
            res["conversations"] = std::move(arr);
            return crow::response(200, res);
        }

        auto body = crow::json::load(req.body);
        if (!body || !body.has("peer_handle") || body["peer_handle"].t() != crow::json::type::String) {
            return json_error(400, "peer_handle is required.");
        }
        models::UserRecord peer;
        if (!ctx.engine.find_user_by_handle(body["peer_handle"].s(), peer)) {
            return json_error(404, "Peer user not found.");
        }
        if (peer.id == user_id) {
            return json_error(400, "Cannot open a conversation with yourself.");
        }
        int64_t conv_id = 0;
        std::string err;
        if (!ctx.db.ensure_conversation(user_id, peer.id, now_ms(), conv_id, err)) {
            return json_error(500, "Failed to create conversation.");
        }
        crow::json::wvalue res;
        res["conversation_id"] = conv_id;
        res["peer"] = user_to_json(peer, false);
        return crow::response(201, res);
    });

    CROW_ROUTE(app, "/api/v1/conversations/<int>/messages").methods(crow::HTTPMethod::Get, crow::HTTPMethod::Post)
    ([&](const crow::request& req, int64_t conv_id) {
        int64_t user_id = 0;
        std::string token_hash;
        if (!authenticate_request(req, ctx, user_id, token_hash)) {
            return json_error(401, "Unauthorized.");
        }
        int64_t ua = 0, ub = 0;
        std::string err;
        if (!ctx.db.get_conversation_by_id(conv_id, ua, ub, err)) {
            return json_error(404, "Conversation not found.");
        }
        if (user_id != ua && user_id != ub) {
            return json_error(403, "Forbidden: not a participant in this conversation.");
        }
        const int64_t peer_id = (user_id == ua) ? ub : ua;

        if (req.method == crow::HTTPMethod::Get) {
            const auto msgs = ctx.engine.get_conversation_history(ua, ub);
            crow::json::wvalue::list arr;
            for (const auto& m : msgs) {
                crow::json::wvalue j;
                j["id"] = m.id;
                j["sender_id"] = m.sender_id;
                j["recipient_id"] = m.recipient_id;
                j["body"] = m.body;
                j["sent_at_ms"] = m.sent_at_ms;
                j["delivered"] = m.delivered;
                arr.push_back(std::move(j));
            }
            crow::json::wvalue res;
            res["messages"] = std::move(arr);
            return crow::response(200, res);
        }

        auto body = crow::json::load(req.body);
        if (!body || !body.has("body") || body["body"].t() != crow::json::type::String) {
            return json_error(400, "String field 'body' is required.");
        }
        models::MessageRecord queued, delivered;
        ScopedActorGuard actor_guard(req, ctx);
        ScopedDsaTransaction dsa_tx(ctx);
        if (!ctx.engine.queue_message(user_id, peer_id, body["body"].s(), now_ms(), queued, err) ||
            !ctx.engine.deliver_next_message(delivered)) {
            return json_error(400, err);
        }
        if (!ctx.db.insert_message(conv_id, delivered, err)) {
            return json_error(500, "Database error persisting message.");
        }
        dsa_tx.commit();

        crow::json::wvalue ws_msg;
        ws_msg["event"] = "message_created";
        ws_msg["conversation_id"] = conv_id;
        ws_msg["sender_id"] = delivered.sender_id;
        ws_msg["body"] = delivered.body;
        ws_msg["sent_at_ms"] = delivered.sent_at_ms;
        ctx.ws_hub.send_user_message(peer_id, ws_msg.dump());

        crow::json::wvalue res;
        res["message"]["id"] = delivered.id;
        res["message"]["sender_id"] = delivered.sender_id;
        res["message"]["recipient_id"] = delivered.recipient_id;
        res["message"]["body"] = delivered.body;
        res["message"]["sent_at_ms"] = delivered.sent_at_ms;
        res["message"]["delivered"] = delivered.delivered;
        return crow::response(201, res);
    });

    // --- Protected DSA Inspector APIs ---
    CROW_ROUTE(app, "/api/v1/dsa/overview").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req) {
        if (!authorize_inspector(req, ctx)) {
            return json_error(403, "Forbidden: valid X-Inspector-Key header required.");
        }
        const auto st = ctx.engine.get_overview_stats();
        crow::json::wvalue res;
        res["users"] = st.users;
        res["tweets"] = st.tweets;
        res["bst_nodes"] = st.bst_nodes;
        res["bst_height"] = st.bst_height;
        res["sorted_users_capacity"] = st.sorted_users_capacity;
        res["hash_users_load_factor"] = st.hash_users_load_factor;
        res["hash_tweets_load_factor"] = st.hash_tweets_load_factor;
        res["pending_notifications"] = st.pending_notifications;
        res["pending_messages"] = st.pending_messages;
        res["dsa_events_buffered"] = st.dsa_events_buffered;
        res["total_engagement"] = st.total_engagement;
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/dsa/events").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req) {
        if (!authorize_inspector(req, ctx)) {
            return json_error(403, "Forbidden: valid X-Inspector-Key header required.");
        }
        const auto events = ctx.engine.get_recent_dsa_events();
        crow::json::wvalue::list arr;
        for (const auto& ev : events) arr.push_back(dsa_event_to_json(ev));
        crow::json::wvalue res;
        res["events"] = std::move(arr);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/dsa/structures/<string>").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req, const std::string& name) {
        if (!authorize_inspector(req, ctx)) {
            return json_error(403, "Forbidden: valid X-Inspector-Key header required.");
        }
        const auto st = ctx.engine.get_overview_stats();
        crow::json::wvalue res;
        res["structure"] = name;
        if (name == "linked_lists") {
            crow::json::wvalue::list links;
            for (const auto& l : ctx.engine.get_timeline_node_links(25)) links.push_back(l);
            res["timeline_nodes"] = std::move(links);
            res["size"] = st.tweets;
        } else if (name == "trees") {
            crow::json::wvalue::list in, pre, post;
            for (const auto& h : ctx.engine.get_bst_inorder_handles()) in.push_back(h);
            for (const auto& h : ctx.engine.get_bst_preorder_handles()) pre.push_back(h);
            for (const auto& h : ctx.engine.get_bst_postorder_handles()) post.push_back(h);
            res["node_count"] = st.bst_nodes;
            res["height"] = st.bst_height;
            res["inorder"] = std::move(in);
            res["preorder"] = std::move(pre);
            res["postorder"] = std::move(post);
        } else if (name == "priority_queue") {
            crow::json::wvalue::list arr;
            for (const auto& tr : ctx.engine.get_trending_hashtags(now_ms())) {
                crow::json::wvalue item;
                item["tag"] = tr.tag;
                item["count"] = tr.count;
                item["score"] = tr.score;
                arr.push_back(std::move(item));
            }
            res["trending"] = std::move(arr);
        } else if (name == "hashing") {
            res["users_load_factor"] = st.hash_users_load_factor;
            res["tweets_load_factor"] = st.hash_tweets_load_factor;
            res["users_count"] = st.users;
            res["tweets_count"] = st.tweets;
        } else if (name == "queues") {
            res["pending_notifications"] = st.pending_notifications;
            res["pending_messages"] = st.pending_messages;
            res["dsa_events_buffered"] = st.dsa_events_buffered;
        } else if (name == "arrays") {
            res["sorted_users_capacity"] = st.sorted_users_capacity;
            res["total_engagement"] = st.total_engagement;
        } else {
            return json_error(404, "Unknown structure name.");
        }
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/dsa/compare/sorting").methods(crow::HTTPMethod::Post)
    ([&](const crow::request& req) {
        if (!authorize_inspector(req, ctx)) {
            return json_error(403, "Forbidden: valid X-Inspector-Key header required.");
        }
        if (!ctx.bench_limiter.allow(req.remote_ip_address)) {
            return json_error(429, "Rate limit exceeded for comparison endpoint.");
        }
        const auto rows = ctx.engine.compare_sorting_algorithms();
        crow::json::wvalue::list arr;
        for (const auto& r : rows) {
            crow::json::wvalue j;
            j["algorithm"] = r.algorithm;
            j["count"] = r.count;
            j["comparisons"] = r.comparisons;
            j["swaps"] = r.swaps;
            j["moves"] = r.moves;
            j["duration_ns"] = r.duration_ns;
            j["stable"] = r.stable;
            arr.push_back(std::move(j));
        }
        crow::json::wvalue res;
        res["results"] = std::move(arr);
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/dsa/compare/searching").methods(crow::HTTPMethod::Post)
    ([&](const crow::request& req) {
        if (!authorize_inspector(req, ctx)) {
            return json_error(403, "Forbidden: valid X-Inspector-Key header required.");
        }
        auto body = crow::json::load(req.body);
        const std::string handle =
            (body && body.has("handle") && body["handle"].t() == crow::json::type::String)
                ? std::string(body["handle"].s())
                : "ada_lovelace";
        models::UserRecord u;
        dsa::SearchResult bin_m;
        const bool found = ctx.engine.search_user_exact_binary(handle, u, &bin_m);
        crow::json::wvalue res;
        res["query"] = handle;
        res["found"] = found;
        res["binary_search"]["comparisons"] = bin_m.comparisons;
        res["binary_search"]["duration_ns"] = bin_m.duration_ns;
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/dsa/compare/hashing").methods(crow::HTTPMethod::Post)
    ([&](const crow::request& req) {
        if (!authorize_inspector(req, ctx)) {
            return json_error(403, "Forbidden: valid X-Inspector-Key header required.");
        }
        if (!ctx.bench_limiter.allow(req.remote_ip_address)) {
            return json_error(429, "Rate limit exceeded.");
        }
        dsa::HashTableChaining<int64_t, int64_t> chain(16);
        dsa::HashTableLinearProbing<int64_t, int64_t> probe(16);
        dsa::HashStats cs, ps;
        for (int64_t i = 0; i < 200; ++i) {
            chain.insert_or_assign(i * 7, i, &cs);
            probe.insert_or_assign(i * 7, i, &ps);
        }
        crow::json::wvalue res;
        res["chaining"]["collisions"] = cs.collisions;
        res["chaining"]["probes"] = cs.probes;
        res["chaining"]["rehashes"] = cs.rehashes;
        res["linear_probing"]["collisions"] = ps.collisions;
        res["linear_probing"]["probes"] = ps.probes;
        res["linear_probing"]["rehashes"] = ps.rehashes;
        return crow::response(200, res);
    });

    CROW_ROUTE(app, "/api/v1/dsa/benchmarks").methods(crow::HTTPMethod::Get)
    ([&](const crow::request& req) {
        if (!authorize_inspector(req, ctx)) {
            return json_error(403, "Forbidden: valid X-Inspector-Key header required.");
        }
        const auto rows = ctx.engine.compare_sorting_algorithms();
        crow::json::wvalue::list arr;
        for (const auto& r : rows) {
            crow::json::wvalue j;
            j["algorithm"] = r.algorithm;
            j["count"] = r.count;
            j["duration_ns"] = r.duration_ns;
            arr.push_back(std::move(j));
        }
        crow::json::wvalue res;
        res["live_dataset_sorting"] = std::move(arr);
        return crow::response(200, res);
    });

    // --- Authenticated WebSocket Stream ---
    if (ctx.config.enable_websockets) {
        CROW_WEBSOCKET_ROUTE(app, "/ws/v1/stream")
            .onopen([&](crow::websocket::connection& conn) {
                ctx.ws_hub.on_open(conn);
            })
            .onmessage([&](crow::websocket::connection& conn, const std::string& data, bool) {
                ctx.ws_hub.on_message(conn, data);
            })
            .onclose([&](crow::websocket::connection& conn, const std::string&) {
                ctx.ws_hub.on_close(conn);
            });
    }

    // --- Narrowly Scoped Static Hosting for Desktop Website (web/) ---
    auto resolve_web_root = [&]() -> fs::path {
        if (!ctx.config.web_dir.empty() && fs::exists(ctx.config.web_dir)) {
            return fs::weakly_canonical(ctx.config.web_dir);
        }
        const std::vector<fs::path> candidates = {
            fs::current_path() / "web",
            fs::current_path() / ".." / "web",
            fs::current_path() / ".." / ".." / "web",
            fs::current_path() / ".." / ".." / ".." / "web",
        };
        for (const auto& c : candidates) {
            if (fs::exists(c / "index.html")) {
                return fs::weakly_canonical(c);
            }
        }
        return {};
    };

    const fs::path web_root = resolve_web_root();
    auto serve_web_asset = [web_root](const std::string& rel_path) -> crow::response {
        if (web_root.empty()) {
            return crow::response(404, "Web directory not configured.");
        }
        if (rel_path.find("..") != std::string::npos || rel_path.find('\\') != std::string::npos) {
            return crow::response(403, "Forbidden");
        }
        const fs::path candidate = fs::weakly_canonical(web_root / rel_path);
        const std::string root_str = web_root.string();
        const std::string cand_str = candidate.string();
        if (cand_str.compare(0, root_str.size(), root_str) != 0 || !fs::is_regular_file(candidate)) {
            return crow::response(404, "Not found");
        }
        const std::string ext = candidate.extension().string();
        std::string content_type;
        if (ext == ".html") content_type = "text/html; charset=utf-8";
        else if (ext == ".css") content_type = "text/css; charset=utf-8";
        else if (ext == ".js") content_type = "application/javascript; charset=utf-8";
        else if (ext == ".svg") content_type = "image/svg+xml";
        else if (ext == ".png") content_type = "image/png";
        else if (ext == ".json") content_type = "application/json; charset=utf-8";
        else return crow::response(403, "Forbidden file type");

        std::ifstream ifs(candidate, std::ios::binary);
        if (!ifs.is_open()) {
            return crow::response(404, "Not found");
        }
        std::ostringstream ss;
        ss << ifs.rdbuf();
        crow::response res(200, ss.str());
        res.set_header("Content-Type", content_type);
        res.set_header("Cache-Control", "no-store");
        res.set_header("X-Content-Type-Options", "nosniff");
        res.set_header("Content-Security-Policy",
                       "default-src 'self'; connect-src 'self' ws: wss:; img-src 'self' data:; style-src 'self'; script-src 'self';");
        return res;
    };

    CROW_ROUTE(app, "/")([serve_web_asset]() {
        return serve_web_asset("index.html");
    });

    CROW_ROUTE(app, "/<path>")([serve_web_asset](const std::string& path) {
        if (path.rfind("api/", 0) == 0 || path.rfind("ws/", 0) == 0 || path == "health") {
            return crow::response(404, "Not found");
        }
        return serve_web_asset(path);
    });
}

}  // namespace xclone::api
