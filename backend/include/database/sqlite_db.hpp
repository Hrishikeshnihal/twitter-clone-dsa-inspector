#pragma once

#include "../models/domain_models.hpp"
#include "../services/twitter_engine.hpp"

#include <sqlite3.h>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace xclone::database {

class SqliteDb {
public:
    explicit SqliteDb(std::string db_path);
    ~SqliteDb();

    SqliteDb(const SqliteDb&) = delete;
    SqliteDb& operator=(const SqliteDb&) = delete;

    bool open_and_migrate(std::string& err_out);
    bool is_open() const noexcept { return db_ != nullptr; }

    /// Reconstructs all C++ engine structures from persisted SQLite records on startup.
    bool load_into_engine(services::TwitterEngine& engine, std::string& err_out);

    // --- Users & Sessions ---
    bool insert_user_with_credentials(const models::UserRecord& user,
                                      const std::string& argon2_hash,
                                      std::string& err_out);
    bool update_user_profile(int64_t user_id,
                             const std::string& display_name,
                             const std::string& bio,
                             std::string& err_out);
    bool create_session(const std::string& token_hash,
                        int64_t user_id,
                        int64_t created_at_ms,
                        int64_t expires_at_ms,
                        std::string& err_out);
    bool validate_session(const std::string& token_hash,
                          int64_t now_ms,
                          int64_t& out_user_id);
    bool revoke_session(const std::string& token_hash);

    // --- Tweets, Media, Undo, Engagement ---
    bool insert_tweet(const models::TweetRecord& tweet,
                      const std::vector<std::string>& hashtags,
                      std::string& err_out);
    bool mark_tweet_deleted(int64_t tweet_id, int64_t user_id, int64_t now_ms, std::string& err_out);
    bool restore_tweet(int64_t tweet_id, int64_t user_id, std::string& err_out);

    // --- Interactions ---
    bool insert_like(int64_t user_id, int64_t tweet_id, int64_t now_ms, std::string& err_out);
    bool delete_like(int64_t user_id, int64_t tweet_id, std::string& err_out);

    bool insert_repost(int64_t user_id, int64_t tweet_id, int64_t now_ms, std::string& err_out);
    bool delete_repost(int64_t user_id, int64_t tweet_id, std::string& err_out);

    bool insert_bookmark(int64_t user_id, int64_t tweet_id, int64_t now_ms, std::string& err_out);
    bool delete_bookmark(int64_t user_id, int64_t tweet_id, std::string& err_out);

    bool insert_reply(const models::ReplyRecord& reply, std::string& err_out);

    bool insert_follow(int64_t follower_id, int64_t followee_id, int64_t now_ms, std::string& err_out);
    bool delete_follow(int64_t follower_id, int64_t followee_id, std::string& err_out);

    // --- Notifications & Direct Messages ---
    bool insert_notification(const models::NotificationRecord& notif, std::string& err_out);
    bool mark_notification_read(int64_t user_id, int64_t notif_id, std::string& err_out);
    bool mark_all_notifications_read(int64_t user_id, std::string& err_out);

    bool ensure_conversation(int64_t user_a,
                             int64_t user_b,
                             int64_t now_ms,
                             int64_t& out_conversation_id,
                             std::string& err_out);
    bool get_user_conversations(int64_t user_id,
                                std::vector<std::pair<int64_t, int64_t>>& out_conv_and_peer,
                                std::string& err_out);
    bool get_conversation_by_id(int64_t conv_id,
                                int64_t& out_user_a,
                                int64_t& out_user_b,
                                std::string& err_out);
    bool insert_message(int64_t conversation_id,
                        const models::MessageRecord& msg,
                        std::string& err_out);

private:
    std::string db_path_;
    sqlite3* db_ = nullptr;
    mutable std::mutex db_mutex_;

    bool exec_sql_unlocked(const char* sql, std::string& err_out);
    bool apply_migrations_unlocked(std::string& err_out);
};

}  // namespace xclone::database
