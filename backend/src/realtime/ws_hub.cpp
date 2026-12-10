#include "realtime/ws_hub.hpp"

#include <chrono>

namespace xclone::realtime {

namespace {

int64_t now_epoch_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

}  // namespace

WsHub::WsHub(database::SqliteDb& db, std::string inspector_key)
    : db_(db),
      inspector_key_(std::move(inspector_key)),
      dsa_worker_(&WsHub::dsa_dispatch_loop, this) {}

WsHub::~WsHub() {
    {
        std::lock_guard<std::mutex> lk(dsa_queue_mutex_);
        stop_worker_ = true;
    }
    dsa_queue_cv_.notify_all();
    if (dsa_worker_.joinable()) {
        dsa_worker_.join();
    }
}

void WsHub::on_open(crow::websocket::connection& conn) {
    {
        std::lock_guard<std::mutex> lk(mutex_);
        WsClientSession sess;
        sess.conn = &conn;
        clients_[&conn] = sess;
    }
    crow::json::wvalue hello;
    hello["event"] = "auth_required";
    hello["message"] = "Send {\"type\":\"auth\",\"token\":\"...\",\"channels\":[...]}";
    conn.send_text(hello.dump());
}

void WsHub::on_message(crow::websocket::connection& conn, const std::string& data) {
    auto json = crow::json::load(data);
    if (!json || !json.has("type") || json["type"].t() != crow::json::type::String) {
        return;
    }

    const std::string msg_type = json["type"].s();
    if (msg_type != "auth") {
        return;
    }

    const std::string token =
        (json.has("token") && json["token"].t() == crow::json::type::String)
            ? std::string(json["token"].s())
            : "";

    std::string token_hash;
    int64_t user_id = 0;
    if (token.empty() ||
        !security::CryptoService::sha256_hex(token, token_hash) ||
        !db_.validate_session(token_hash, now_epoch_ms(), user_id)) {
        crow::json::wvalue err;
        err["event"] = "auth_error";
        err["error"] = "Invalid or expired session token.";
        conn.send_text(err.dump());
        conn.close("Unauthorized");
        return;
    }

    bool sub_timeline = true;
    bool sub_notifications = true;
    bool sub_messages = true;
    bool sub_dsa = false;

    if (json.has("channels") && json["channels"].t() == crow::json::type::List) {
        sub_timeline = false;
        sub_notifications = false;
        sub_messages = false;
        for (const auto& ch : json["channels"]) {
            if (ch.t() == crow::json::type::String) {
                const std::string s = ch.s();
                if (s == "timeline") sub_timeline = true;
                if (s == "notifications") sub_notifications = true;
                if (s == "messages") sub_messages = true;
                if (s == "dsa") sub_dsa = true;
            }
        }
    }

    if (sub_dsa) {
        const std::string key =
            (json.has("inspector_key") && json["inspector_key"].t() == crow::json::type::String)
                ? std::string(json["inspector_key"].s())
                : "";
        if (inspector_key_.empty() || key != inspector_key_) {
            sub_dsa = false;
        }
    }

    {
        std::lock_guard<std::mutex> lk(mutex_);
        auto it = clients_.find(&conn);
        if (it != clients_.end()) {
            it->second.authenticated = true;
            it->second.user_id = user_id;
            it->second.sub_timeline = sub_timeline;
            it->second.sub_notifications = sub_notifications;
            it->second.sub_messages = sub_messages;
            it->second.sub_dsa = sub_dsa;
        }
    }

    crow::json::wvalue ok;
    ok["event"] = "authenticated";
    ok["user_id"] = user_id;
    ok["dsa_authorized"] = sub_dsa;
    conn.send_text(ok.dump());
}

void WsHub::on_close(crow::websocket::connection& conn) {
    std::lock_guard<std::mutex> lk(mutex_);
    clients_.erase(&conn);
}

void WsHub::broadcast_timeline_event(const std::string& json_payload) {
    std::vector<crow::websocket::connection*> targets;
    {
        std::lock_guard<std::mutex> lk(mutex_);
        for (const auto& kv : clients_) {
            if (kv.second.authenticated && kv.second.sub_timeline) {
                targets.push_back(kv.first);
            }
        }
    }
    for (auto* c : targets) {
        c->send_text(json_payload);
    }
}

void WsHub::send_user_notification(int64_t user_id, const std::string& json_payload) {
    std::vector<crow::websocket::connection*> targets;
    {
        std::lock_guard<std::mutex> lk(mutex_);
        for (const auto& kv : clients_) {
            if (kv.second.authenticated && kv.second.sub_notifications &&
                kv.second.user_id == user_id) {
                targets.push_back(kv.first);
            }
        }
    }
    for (auto* c : targets) {
        c->send_text(json_payload);
    }
}

void WsHub::send_user_message(int64_t user_id, const std::string& json_payload) {
    std::vector<crow::websocket::connection*> targets;
    {
        std::lock_guard<std::mutex> lk(mutex_);
        for (const auto& kv : clients_) {
            if (kv.second.authenticated && kv.second.sub_messages &&
                kv.second.user_id == user_id) {
                targets.push_back(kv.first);
            }
        }
    }
    for (auto* c : targets) {
        c->send_text(json_payload);
    }
}

void WsHub::broadcast_dsa_event(const std::string& json_payload) {
    std::vector<crow::websocket::connection*> targets;
    {
        std::lock_guard<std::mutex> lk(mutex_);
        for (const auto& kv : clients_) {
            if (kv.second.authenticated && kv.second.sub_dsa) {
                targets.push_back(kv.first);
            }
        }
    }
    for (auto* c : targets) {
        c->send_text(json_payload);
    }
}

void WsHub::enqueue_dsa_broadcast(std::string json_payload) {
    {
        std::lock_guard<std::mutex> lk(dsa_queue_mutex_);
        if (stop_worker_) return;
        if (dsa_queue_.size() >= kMaxPendingDsa) {
            dsa_queue_.pop_front();
        }
        dsa_queue_.push_back(std::move(json_payload));
    }
    dsa_queue_cv_.notify_one();
}

void WsHub::dsa_dispatch_loop() {
    while (true) {
        std::string payload;
        {
            std::unique_lock<std::mutex> lk(dsa_queue_mutex_);
            dsa_queue_cv_.wait(lk, [&]() { return stop_worker_ || !dsa_queue_.empty(); });
            if (stop_worker_ && dsa_queue_.empty()) {
                return;
            }
            payload = std::move(dsa_queue_.front());
            dsa_queue_.pop_front();
        }
        broadcast_dsa_event(payload);
    }
}

size_t WsHub::connected_count() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return clients_.size();
}

}  // namespace xclone::realtime
