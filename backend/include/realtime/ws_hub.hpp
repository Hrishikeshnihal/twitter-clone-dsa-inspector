#pragma once

#include "../database/sqlite_db.hpp"
#include "../security/crypto_service.hpp"

#include <crow.h>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace xclone::realtime {

struct WsClientSession {
    crow::websocket::connection* conn = nullptr;
    bool authenticated = false;
    int64_t user_id = 0;
    bool sub_timeline = false;
    bool sub_notifications = false;
    bool sub_messages = false;
    bool sub_dsa = false;
};

/**
 * @brief Authenticated WebSocket hub.
 *
 * Clients authenticate via first-frame JSON `{"type":"auth","token":"...","channels":[...]}`
 * (avoiding session tokens in URL query strings).
 */
class WsHub {
public:
    WsHub(database::SqliteDb& db, std::string inspector_key);
    ~WsHub();

    WsHub(const WsHub&) = delete;
    WsHub& operator=(const WsHub&) = delete;

    void on_open(crow::websocket::connection& conn);
    void on_message(crow::websocket::connection& conn, const std::string& data);
    void on_close(crow::websocket::connection& conn);

    void broadcast_timeline_event(const std::string& json_payload);
    void send_user_notification(int64_t user_id, const std::string& json_payload);
    void send_user_message(int64_t user_id, const std::string& json_payload);
    void broadcast_dsa_event(const std::string& json_payload);
    void enqueue_dsa_broadcast(std::string json_payload);

    size_t connected_count() const;

private:
    static constexpr size_t kMaxPendingDsa = 128;

    database::SqliteDb& db_;
    std::string inspector_key_;
    mutable std::mutex mutex_;
    std::unordered_map<crow::websocket::connection*, WsClientSession> clients_;

    std::mutex dsa_queue_mutex_;
    std::condition_variable dsa_queue_cv_;
    std::deque<std::string> dsa_queue_;
    bool stop_worker_ = false;
    std::thread dsa_worker_;

    void dsa_dispatch_loop();
};

}  // namespace xclone::realtime
