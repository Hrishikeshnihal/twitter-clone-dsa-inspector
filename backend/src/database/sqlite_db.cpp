#include "database/sqlite_db.hpp"

#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;

namespace xclone::database {

namespace {

class StmtGuard {
public:
    explicit StmtGuard(sqlite3_stmt* s = nullptr) : stmt_(s) {}
    ~StmtGuard() {
        if (stmt_ != nullptr) {
            sqlite3_finalize(stmt_);
        }
    }
    StmtGuard(const StmtGuard&) = delete;
    StmtGuard& operator=(const StmtGuard&) = delete;
    sqlite3_stmt* get() const noexcept { return stmt_; }
    sqlite3_stmt** addr() noexcept { return &stmt_; }

private:
    sqlite3_stmt* stmt_;
};

class TxGuard {
public:
    explicit TxGuard(sqlite3* db) : db_(db), committed_(false) {
        active_ = (sqlite3_exec(db_, "BEGIN IMMEDIATE;", nullptr, nullptr, nullptr) == SQLITE_OK);
    }
    ~TxGuard() {
        if (active_ && !committed_) {
            sqlite3_exec(db_, "ROLLBACK;", nullptr, nullptr, nullptr);
        }
    }
    bool active() const noexcept { return active_; }
    bool commit() {
        if (!active_) return false;
        if (sqlite3_exec(db_, "COMMIT;", nullptr, nullptr, nullptr) == SQLITE_OK) {
            committed_ = true;
            return true;
        }
        return false;
    }

private:
    sqlite3* db_;
    bool active_ = false;
    bool committed_ = false;
};

std::string col_str(sqlite3_stmt* s, int idx) {
    const unsigned char* txt = sqlite3_column_text(s, idx);
    return txt ? reinterpret_cast<const char*>(txt) : "";
}

}  // namespace

SqliteDb::SqliteDb(std::string db_path) : db_path_(std::move(db_path)) {}

SqliteDb::~SqliteDb() {
    std::lock_guard<std::mutex> lk(db_mutex_);
    if (db_ != nullptr) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

bool SqliteDb::exec_sql_unlocked(const char* sql, std::string& err_out) {
    char* errmsg = nullptr;
    const int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &errmsg);
    if (rc != SQLITE_OK) {
        err_out = errmsg ? errmsg : sqlite3_errmsg(db_);
        if (errmsg) sqlite3_free(errmsg);
        return false;
    }
    return true;
}

bool SqliteDb::open_and_migrate(std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    if (db_path_ != ":memory:") {
        const fs::path p(db_path_);
        if (p.has_parent_path()) {
            std::error_code ec;
            fs::create_directories(p.parent_path(), ec);
        }
    }

    if (sqlite3_open(db_path_.c_str(), &db_) != SQLITE_OK) {
        err_out = db_ ? sqlite3_errmsg(db_) : "Failed to open SQLite";
        return false;
    }

    if (!exec_sql_unlocked("PRAGMA foreign_keys = ON;", err_out) ||
        !exec_sql_unlocked("PRAGMA journal_mode = WAL;", err_out)) {
        return false;
    }

    return apply_migrations_unlocked(err_out);
}

bool SqliteDb::apply_migrations_unlocked(std::string& err_out) {
    const char* migrations_tbl = R"SQL(
        CREATE TABLE IF NOT EXISTS schema_migrations (
            version INTEGER PRIMARY KEY,
            description TEXT NOT NULL,
            applied_at_ms INTEGER NOT NULL
        );
    )SQL";
    if (!exec_sql_unlocked(migrations_tbl, err_out)) return false;

    int current_version = 0;
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "SELECT COALESCE(MAX(version), 0) FROM schema_migrations;",
                               -1, st.addr(), nullptr) == SQLITE_OK) {
            if (sqlite3_step(st.get()) == SQLITE_ROW) {
                current_version = sqlite3_column_int(st.get(), 0);
            }
        }
    }

    if (current_version < 1) {
        TxGuard tx(db_);
        if (!tx.active()) {
            err_out = "Failed to start migration transaction";
            return false;
        }
        const char* v1_sql = R"SQL(
            CREATE TABLE IF NOT EXISTS users (
                id INTEGER PRIMARY KEY,
                handle TEXT NOT NULL UNIQUE,
                display_name TEXT NOT NULL,
                email TEXT NOT NULL UNIQUE,
                bio TEXT NOT NULL DEFAULT '',
                verified INTEGER NOT NULL DEFAULT 0,
                followers_count INTEGER NOT NULL DEFAULT 0,
                following_count INTEGER NOT NULL DEFAULT 0,
                created_at_ms INTEGER NOT NULL
            );

            CREATE TABLE IF NOT EXISTS user_credentials (
                user_id INTEGER PRIMARY KEY,
                password_hash TEXT NOT NULL,
                updated_at_ms INTEGER NOT NULL,
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS sessions (
                token_hash TEXT PRIMARY KEY,
                user_id INTEGER NOT NULL,
                created_at_ms INTEGER NOT NULL,
                expires_at_ms INTEGER NOT NULL,
                revoked INTEGER NOT NULL DEFAULT 0,
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE
            );
            CREATE INDEX IF NOT EXISTS idx_sessions_user ON sessions(user_id);

            CREATE TABLE IF NOT EXISTS tweets (
                id INTEGER PRIMARY KEY,
                author_id INTEGER NOT NULL,
                body TEXT NOT NULL,
                created_at_ms INTEGER NOT NULL,
                reply_count INTEGER NOT NULL DEFAULT 0,
                repost_count INTEGER NOT NULL DEFAULT 0,
                like_count INTEGER NOT NULL DEFAULT 0,
                view_count INTEGER NOT NULL DEFAULT 1,
                deleted INTEGER NOT NULL DEFAULT 0,
                FOREIGN KEY(author_id) REFERENCES users(id) ON DELETE CASCADE
            );
            CREATE INDEX IF NOT EXISTS idx_tweets_created ON tweets(created_at_ms DESC, id DESC);

            CREATE TABLE IF NOT EXISTS tweet_media (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                tweet_id INTEGER NOT NULL,
                media_label TEXT NOT NULL,
                media_type TEXT NOT NULL DEFAULT 'label',
                FOREIGN KEY(tweet_id) REFERENCES tweets(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS replies (
                id INTEGER PRIMARY KEY,
                parent_tweet_id INTEGER NOT NULL,
                parent_reply_id INTEGER NOT NULL DEFAULT 0,
                author_id INTEGER NOT NULL,
                body TEXT NOT NULL,
                created_at_ms INTEGER NOT NULL,
                FOREIGN KEY(parent_tweet_id) REFERENCES tweets(id) ON DELETE CASCADE,
                FOREIGN KEY(author_id) REFERENCES users(id) ON DELETE CASCADE
            );
            CREATE INDEX IF NOT EXISTS idx_replies_tweet ON replies(parent_tweet_id, created_at_ms ASC);

            CREATE TABLE IF NOT EXISTS likes (
                user_id INTEGER NOT NULL,
                tweet_id INTEGER NOT NULL,
                created_at_ms INTEGER NOT NULL,
                PRIMARY KEY(user_id, tweet_id),
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE,
                FOREIGN KEY(tweet_id) REFERENCES tweets(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS reposts (
                user_id INTEGER NOT NULL,
                tweet_id INTEGER NOT NULL,
                created_at_ms INTEGER NOT NULL,
                PRIMARY KEY(user_id, tweet_id),
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE,
                FOREIGN KEY(tweet_id) REFERENCES tweets(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS bookmarks (
                user_id INTEGER NOT NULL,
                tweet_id INTEGER NOT NULL,
                created_at_ms INTEGER NOT NULL,
                PRIMARY KEY(user_id, tweet_id),
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE,
                FOREIGN KEY(tweet_id) REFERENCES tweets(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS follows (
                follower_id INTEGER NOT NULL,
                followee_id INTEGER NOT NULL,
                created_at_ms INTEGER NOT NULL,
                PRIMARY KEY(follower_id, followee_id),
                FOREIGN KEY(follower_id) REFERENCES users(id) ON DELETE CASCADE,
                FOREIGN KEY(followee_id) REFERENCES users(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS notifications (
                id INTEGER PRIMARY KEY,
                recipient_user_id INTEGER NOT NULL,
                actor_user_id INTEGER NOT NULL,
                actor_handle TEXT NOT NULL,
                kind INTEGER NOT NULL,
                target_tweet_id INTEGER NOT NULL DEFAULT 0,
                excerpt TEXT NOT NULL DEFAULT '',
                created_at_ms INTEGER NOT NULL,
                is_mention INTEGER NOT NULL DEFAULT 0,
                is_read INTEGER NOT NULL DEFAULT 0,
                FOREIGN KEY(recipient_user_id) REFERENCES users(id) ON DELETE CASCADE
            );
            CREATE INDEX IF NOT EXISTS idx_notif_user ON notifications(recipient_user_id, created_at_ms DESC);

            CREATE TABLE IF NOT EXISTS conversations (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                user_a_id INTEGER NOT NULL,
                user_b_id INTEGER NOT NULL,
                created_at_ms INTEGER NOT NULL,
                UNIQUE(user_a_id, user_b_id),
                FOREIGN KEY(user_a_id) REFERENCES users(id) ON DELETE CASCADE,
                FOREIGN KEY(user_b_id) REFERENCES users(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS messages (
                id INTEGER PRIMARY KEY,
                conversation_id INTEGER NOT NULL,
                sender_id INTEGER NOT NULL,
                recipient_id INTEGER NOT NULL,
                body TEXT NOT NULL,
                sent_at_ms INTEGER NOT NULL,
                delivered INTEGER NOT NULL DEFAULT 1,
                FOREIGN KEY(conversation_id) REFERENCES conversations(id) ON DELETE CASCADE,
                FOREIGN KEY(sender_id) REFERENCES users(id) ON DELETE CASCADE,
                FOREIGN KEY(recipient_id) REFERENCES users(id) ON DELETE CASCADE
            );
            CREATE INDEX IF NOT EXISTS idx_messages_conv ON messages(conversation_id, sent_at_ms ASC);

            CREATE TABLE IF NOT EXISTS hashtag_activity (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                tweet_id INTEGER NOT NULL,
                tag TEXT NOT NULL,
                created_at_ms INTEGER NOT NULL,
                FOREIGN KEY(tweet_id) REFERENCES tweets(id) ON DELETE CASCADE
            );
            CREATE INDEX IF NOT EXISTS idx_hashtag_tag ON hashtag_activity(tag);

            CREATE TABLE IF NOT EXISTS undo_history (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                user_id INTEGER NOT NULL,
                tweet_id INTEGER NOT NULL,
                created_at_ms INTEGER NOT NULL,
                undone INTEGER NOT NULL DEFAULT 0,
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS engagement_events (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                user_id INTEGER NOT NULL,
                event_type TEXT NOT NULL,
                timestamp_ms INTEGER NOT NULL
            );

            INSERT INTO schema_migrations(version, description, applied_at_ms)
            VALUES (1, 'Initial Phase 3 relational schema', 0);
        )SQL";
        if (!exec_sql_unlocked(v1_sql, err_out) || !tx.commit()) {
            if (err_out.empty()) err_out = sqlite3_errmsg(db_);
            return false;
        }
    }
    return true;
}

bool SqliteDb::load_into_engine(services::TwitterEngine& engine, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);

    // 1. Load users + credentials
    {
        const char* sql = R"SQL(
            SELECT u.id, u.handle, u.display_name, u.email, c.password_hash,
                   u.bio, u.verified, u.followers_count, u.following_count, u.created_at_ms
            FROM users u
            JOIN user_credentials c ON c.user_id = u.id
            ORDER BY u.id ASC;
        )SQL";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        while (sqlite3_step(st.get()) == SQLITE_ROW) {
            models::UserRecord u;
            u.id = sqlite3_column_int64(st.get(), 0);
            u.handle = col_str(st.get(), 1);
            u.display_name = col_str(st.get(), 2);
            u.email = col_str(st.get(), 3);
            u.password_hash = col_str(st.get(), 4);
            u.bio = col_str(st.get(), 5);
            u.verified = sqlite3_column_int(st.get(), 6) != 0;
            u.followers_count = sqlite3_column_int64(st.get(), 7);
            u.following_count = sqlite3_column_int64(st.get(), 8);
            u.created_at_ms = sqlite3_column_int64(st.get(), 9);
            engine.reconstruct_user(u);
        }
    }

    // 2. Load active tweets newest-first into DoublyLinkedList
    {
        const char* sql = R"SQL(
            SELECT t.id, t.author_id, u.handle, u.display_name, u.verified,
                   t.body, COALESCE(m.media_label, ''), t.created_at_ms,
                   t.reply_count, t.repost_count, t.like_count, t.view_count
            FROM tweets t
            JOIN users u ON u.id = t.author_id
            LEFT JOIN tweet_media m ON m.tweet_id = t.id
            WHERE t.deleted = 0
            ORDER BY t.created_at_ms DESC, t.id DESC;
        )SQL";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        while (sqlite3_step(st.get()) == SQLITE_ROW) {
            models::TweetRecord t;
            t.id = sqlite3_column_int64(st.get(), 0);
            t.author_id = sqlite3_column_int64(st.get(), 1);
            t.author_handle = col_str(st.get(), 2);
            t.author_name = col_str(st.get(), 3);
            t.author_verified = sqlite3_column_int(st.get(), 4) != 0;
            t.body = col_str(st.get(), 5);
            t.media_label = col_str(st.get(), 6);
            t.created_at_ms = sqlite3_column_int64(st.get(), 7);
            t.reply_count = sqlite3_column_int64(st.get(), 8);
            t.repost_count = sqlite3_column_int64(st.get(), 9);
            t.like_count = sqlite3_column_int64(st.get(), 10);
            t.view_count = sqlite3_column_int64(st.get(), 11);
            engine.reconstruct_tweet(t);
        }
    }

    // 3. Likes, Reposts, Bookmarks, Follows
    auto load_pairs = [&](const char* sql, auto fn) {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) == SQLITE_OK) {
            while (sqlite3_step(st.get()) == SQLITE_ROW) {
                fn(sqlite3_column_int64(st.get(), 0), sqlite3_column_int64(st.get(), 1));
            }
        }
    };
    load_pairs("SELECT user_id, tweet_id FROM likes;", [&](int64_t u, int64_t t) { engine.reconstruct_like(u, t); });
    load_pairs("SELECT user_id, tweet_id FROM reposts;", [&](int64_t u, int64_t t) { engine.reconstruct_repost(u, t); });
    load_pairs("SELECT user_id, tweet_id FROM bookmarks;", [&](int64_t u, int64_t t) { engine.reconstruct_bookmark(u, t); });
    load_pairs("SELECT follower_id, followee_id FROM follows;", [&](int64_t a, int64_t b) { engine.reconstruct_follow(a, b); });

    // 4. Replies
    {
        const char* sql = R"SQL(
            SELECT r.id, r.parent_tweet_id, r.parent_reply_id, r.author_id, u.handle, r.body, r.created_at_ms
            FROM replies r JOIN users u ON u.id = r.author_id
            ORDER BY r.created_at_ms ASC, r.id ASC;
        )SQL";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) == SQLITE_OK) {
            while (sqlite3_step(st.get()) == SQLITE_ROW) {
                models::ReplyRecord r;
                r.id = sqlite3_column_int64(st.get(), 0);
                r.parent_tweet_id = sqlite3_column_int64(st.get(), 1);
                r.parent_reply_id = sqlite3_column_int64(st.get(), 2);
                r.author_id = sqlite3_column_int64(st.get(), 3);
                r.author_handle = col_str(st.get(), 4);
                r.body = col_str(st.get(), 5);
                r.created_at_ms = sqlite3_column_int64(st.get(), 6);
                engine.reconstruct_reply(r);
            }
        }
    }

    // 5. Notifications
    {
        const char* sql = R"SQL(
            SELECT id, recipient_user_id, actor_user_id, actor_handle, kind,
                   target_tweet_id, excerpt, created_at_ms, is_mention, is_read
            FROM notifications ORDER BY created_at_ms ASC, id ASC;
        )SQL";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) == SQLITE_OK) {
            while (sqlite3_step(st.get()) == SQLITE_ROW) {
                models::NotificationRecord n;
                n.id = sqlite3_column_int64(st.get(), 0);
                n.recipient_user_id = sqlite3_column_int64(st.get(), 1);
                n.actor_user_id = sqlite3_column_int64(st.get(), 2);
                n.actor_handle = col_str(st.get(), 3);
                n.kind = static_cast<models::NotificationKind>(sqlite3_column_int(st.get(), 4));
                n.target_tweet_id = sqlite3_column_int64(st.get(), 5);
                n.excerpt = col_str(st.get(), 6);
                n.created_at_ms = sqlite3_column_int64(st.get(), 7);
                n.is_mention = sqlite3_column_int(st.get(), 8) != 0;
                n.is_read = sqlite3_column_int(st.get(), 9) != 0;
                engine.reconstruct_notification(n);
            }
        }
    }

    // 6. Messages
    {
        const char* sql = "SELECT id, sender_id, recipient_id, body, sent_at_ms, delivered FROM messages ORDER BY sent_at_ms ASC, id ASC;";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) == SQLITE_OK) {
            while (sqlite3_step(st.get()) == SQLITE_ROW) {
                models::MessageRecord m;
                m.id = sqlite3_column_int64(st.get(), 0);
                m.sender_id = sqlite3_column_int64(st.get(), 1);
                m.recipient_id = sqlite3_column_int64(st.get(), 2);
                m.body = col_str(st.get(), 3);
                m.sent_at_ms = sqlite3_column_int64(st.get(), 4);
                m.delivered = sqlite3_column_int(st.get(), 5) != 0;
                engine.reconstruct_message(m);
            }
        }
    }

    // 7. Engagement events
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "SELECT timestamp_ms FROM engagement_events;", -1, st.addr(), nullptr) == SQLITE_OK) {
            while (sqlite3_step(st.get()) == SQLITE_ROW) {
                engine.reconstruct_engagement(sqlite3_column_int64(st.get(), 0));
            }
        }
    }

    engine.finalize_reconstruction();
    return true;
}

bool SqliteDb::insert_user_with_credentials(const models::UserRecord& user,
                                            const std::string& argon2_hash,
                                            std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    TxGuard tx(db_);
    if (!tx.active()) {
        err_out = "Failed to begin transaction";
        return false;
    }

    {
        const char* sql = R"SQL(
            INSERT INTO users (id, handle, display_name, email, bio, verified, followers_count, following_count, created_at_ms)
            VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);
        )SQL";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        sqlite3_bind_int64(st.get(), 1, user.id);
        sqlite3_bind_text(st.get(), 2, user.handle.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st.get(), 3, user.display_name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st.get(), 4, user.email.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st.get(), 5, user.bio.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(st.get(), 6, user.verified ? 1 : 0);
        sqlite3_bind_int64(st.get(), 7, user.followers_count);
        sqlite3_bind_int64(st.get(), 8, user.following_count);
        sqlite3_bind_int64(st.get(), 9, user.created_at_ms);
        if (sqlite3_step(st.get()) != SQLITE_DONE) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
    }

    {
        const char* sql = "INSERT INTO user_credentials (user_id, password_hash, updated_at_ms) VALUES (?, ?, ?);";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        sqlite3_bind_int64(st.get(), 1, user.id);
        sqlite3_bind_text(st.get(), 2, argon2_hash.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(st.get(), 3, user.created_at_ms);
        if (sqlite3_step(st.get()) != SQLITE_DONE) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
    }

    if (!tx.commit()) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    return true;
}

bool SqliteDb::update_user_profile(int64_t user_id,
                                   const std::string& display_name,
                                   const std::string& bio,
                                   std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    const char* sql = "UPDATE users SET display_name = ?, bio = ? WHERE id = ?;";
    StmtGuard st;
    if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    sqlite3_bind_text(st.get(), 1, display_name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st.get(), 2, bio.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(st.get(), 3, user_id);
    if (sqlite3_step(st.get()) != SQLITE_DONE) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    return true;
}

bool SqliteDb::create_session(const std::string& token_hash,
                              int64_t user_id,
                              int64_t created_at_ms,
                              int64_t expires_at_ms,
                              std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    const char* sql = "INSERT INTO sessions (token_hash, user_id, created_at_ms, expires_at_ms, revoked) VALUES (?, ?, ?, ?, 0);";
    StmtGuard st;
    if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    sqlite3_bind_text(st.get(), 1, token_hash.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(st.get(), 2, user_id);
    sqlite3_bind_int64(st.get(), 3, created_at_ms);
    sqlite3_bind_int64(st.get(), 4, expires_at_ms);
    if (sqlite3_step(st.get()) != SQLITE_DONE) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    return true;
}

bool SqliteDb::validate_session(const std::string& token_hash,
                                int64_t now_ms,
                                int64_t& out_user_id) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    const char* sql = "SELECT user_id, expires_at_ms, revoked FROM sessions WHERE token_hash = ? LIMIT 1;";
    StmtGuard st;
    if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) return false;
    sqlite3_bind_text(st.get(), 1, token_hash.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(st.get()) != SQLITE_ROW) return false;
    const int64_t uid = sqlite3_column_int64(st.get(), 0);
    const int64_t expires = sqlite3_column_int64(st.get(), 1);
    const int revoked = sqlite3_column_int(st.get(), 2);
    if (revoked != 0 || now_ms > expires) return false;
    out_user_id = uid;
    return true;
}

bool SqliteDb::revoke_session(const std::string& token_hash) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    const char* sql = "UPDATE sessions SET revoked = 1 WHERE token_hash = ?;";
    StmtGuard st;
    if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) return false;
    sqlite3_bind_text(st.get(), 1, token_hash.c_str(), -1, SQLITE_TRANSIENT);
    return sqlite3_step(st.get()) == SQLITE_DONE && sqlite3_changes(db_) > 0;
}

bool SqliteDb::insert_tweet(const models::TweetRecord& tweet,
                            const std::vector<std::string>& hashtags,
                            std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    TxGuard tx(db_);
    if (!tx.active()) {
        err_out = "Failed to begin transaction";
        return false;
    }

    {
        const char* sql = R"SQL(
            INSERT INTO tweets (id, author_id, body, created_at_ms, reply_count, repost_count, like_count, view_count, deleted)
            VALUES (?, ?, ?, ?, ?, ?, ?, ?, 0);
        )SQL";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        sqlite3_bind_int64(st.get(), 1, tweet.id);
        sqlite3_bind_int64(st.get(), 2, tweet.author_id);
        sqlite3_bind_text(st.get(), 3, tweet.body.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(st.get(), 4, tweet.created_at_ms);
        sqlite3_bind_int64(st.get(), 5, tweet.reply_count);
        sqlite3_bind_int64(st.get(), 6, tweet.repost_count);
        sqlite3_bind_int64(st.get(), 7, tweet.like_count);
        sqlite3_bind_int64(st.get(), 8, tweet.view_count);
        if (sqlite3_step(st.get()) != SQLITE_DONE) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
    }

    if (!tweet.media_label.empty()) {
        const char* sql = "INSERT INTO tweet_media (tweet_id, media_label) VALUES (?, ?);";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, tweet.id);
            sqlite3_bind_text(st.get(), 2, tweet.media_label.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(st.get());
        }
    }

    for (const std::string& tag : hashtags) {
        const char* sql = "INSERT INTO hashtag_activity (tweet_id, tag, created_at_ms) VALUES (?, ?, ?);";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, tweet.id);
            sqlite3_bind_text(st.get(), 2, tag.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int64(st.get(), 3, tweet.created_at_ms);
            sqlite3_step(st.get());
        }
    }

    {
        const char* sql = "INSERT INTO engagement_events (user_id, event_type, timestamp_ms) VALUES (?, 'tweet', ?);";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, tweet.author_id);
            sqlite3_bind_int64(st.get(), 2, tweet.created_at_ms);
            sqlite3_step(st.get());
        }
    }

    if (!tx.commit()) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    return true;
}

bool SqliteDb::mark_tweet_deleted(int64_t tweet_id,
                                  int64_t user_id,
                                  int64_t now_ms,
                                  std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    TxGuard tx(db_);
    if (!tx.active()) return false;
    {
        const char* sql = "UPDATE tweets SET deleted = 1 WHERE id = ? AND author_id = ?;";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        sqlite3_bind_int64(st.get(), 1, tweet_id);
        sqlite3_bind_int64(st.get(), 2, user_id);
        if (sqlite3_step(st.get()) != SQLITE_DONE) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
    }
    {
        const char* sql = "INSERT INTO undo_history (user_id, tweet_id, created_at_ms, undone) VALUES (?, ?, ?, 0);";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, user_id);
            sqlite3_bind_int64(st.get(), 2, tweet_id);
            sqlite3_bind_int64(st.get(), 3, now_ms);
            sqlite3_step(st.get());
        }
    }
    return tx.commit();
}

bool SqliteDb::restore_tweet(int64_t tweet_id, int64_t user_id, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    const char* sql = "UPDATE tweets SET deleted = 0 WHERE id = ? AND author_id = ?;";
    StmtGuard st;
    if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    sqlite3_bind_int64(st.get(), 1, tweet_id);
    sqlite3_bind_int64(st.get(), 2, user_id);
    return sqlite3_step(st.get()) == SQLITE_DONE;
}

bool SqliteDb::insert_like(int64_t user_id, int64_t tweet_id, int64_t now_ms, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    TxGuard tx(db_);
    if (!tx.active()) return false;
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "INSERT INTO likes (user_id, tweet_id, created_at_ms) VALUES (?, ?, ?);",
                               -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        sqlite3_bind_int64(st.get(), 1, user_id);
        sqlite3_bind_int64(st.get(), 2, tweet_id);
        sqlite3_bind_int64(st.get(), 3, now_ms);
        if (sqlite3_step(st.get()) != SQLITE_DONE) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
    }
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "UPDATE tweets SET like_count = like_count + 1 WHERE id = ?;",
                               -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, tweet_id);
            sqlite3_step(st.get());
        }
    }
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "INSERT INTO engagement_events (user_id, event_type, timestamp_ms) VALUES (?, 'like', ?);",
                               -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, user_id);
            sqlite3_bind_int64(st.get(), 2, now_ms);
            sqlite3_step(st.get());
        }
    }
    return tx.commit();
}

bool SqliteDb::delete_like(int64_t user_id, int64_t tweet_id, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    TxGuard tx(db_);
    if (!tx.active()) return false;
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "DELETE FROM likes WHERE user_id = ? AND tweet_id = ?;",
                               -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        sqlite3_bind_int64(st.get(), 1, user_id);
        sqlite3_bind_int64(st.get(), 2, tweet_id);
        if (sqlite3_step(st.get()) != SQLITE_DONE) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
    }
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "UPDATE tweets SET like_count = MAX(0, like_count - 1) WHERE id = ?;",
                               -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, tweet_id);
            sqlite3_step(st.get());
        }
    }
    return tx.commit();
}

bool SqliteDb::insert_repost(int64_t user_id, int64_t tweet_id, int64_t now_ms, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    TxGuard tx(db_);
    if (!tx.active()) return false;
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "INSERT INTO reposts (user_id, tweet_id, created_at_ms) VALUES (?, ?, ?);",
                               -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        sqlite3_bind_int64(st.get(), 1, user_id);
        sqlite3_bind_int64(st.get(), 2, tweet_id);
        sqlite3_bind_int64(st.get(), 3, now_ms);
        if (sqlite3_step(st.get()) != SQLITE_DONE) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
    }
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "UPDATE tweets SET repost_count = repost_count + 1 WHERE id = ?;",
                               -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, tweet_id);
            sqlite3_step(st.get());
        }
    }
    return tx.commit();
}

bool SqliteDb::delete_repost(int64_t user_id, int64_t tweet_id, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    TxGuard tx(db_);
    if (!tx.active()) return false;
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "DELETE FROM reposts WHERE user_id = ? AND tweet_id = ?;",
                               -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        sqlite3_bind_int64(st.get(), 1, user_id);
        sqlite3_bind_int64(st.get(), 2, tweet_id);
        if (sqlite3_step(st.get()) != SQLITE_DONE) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
    }
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "UPDATE tweets SET repost_count = MAX(0, repost_count - 1) WHERE id = ?;",
                               -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, tweet_id);
            sqlite3_step(st.get());
        }
    }
    return tx.commit();
}

bool SqliteDb::insert_bookmark(int64_t user_id, int64_t tweet_id, int64_t now_ms, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    StmtGuard st;
    if (sqlite3_prepare_v2(db_, "INSERT INTO bookmarks (user_id, tweet_id, created_at_ms) VALUES (?, ?, ?);",
                           -1, st.addr(), nullptr) != SQLITE_OK) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    sqlite3_bind_int64(st.get(), 1, user_id);
    sqlite3_bind_int64(st.get(), 2, tweet_id);
    sqlite3_bind_int64(st.get(), 3, now_ms);
    if (sqlite3_step(st.get()) != SQLITE_DONE) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    return true;
}

bool SqliteDb::delete_bookmark(int64_t user_id, int64_t tweet_id, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    StmtGuard st;
    if (sqlite3_prepare_v2(db_, "DELETE FROM bookmarks WHERE user_id = ? AND tweet_id = ?;",
                           -1, st.addr(), nullptr) != SQLITE_OK) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    sqlite3_bind_int64(st.get(), 1, user_id);
    sqlite3_bind_int64(st.get(), 2, tweet_id);
    return sqlite3_step(st.get()) == SQLITE_DONE;
}

bool SqliteDb::insert_reply(const models::ReplyRecord& reply, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    TxGuard tx(db_);
    if (!tx.active()) return false;
    {
        const char* sql = "INSERT INTO replies (id, parent_tweet_id, parent_reply_id, author_id, body, created_at_ms) VALUES (?, ?, ?, ?, ?, ?);";
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        sqlite3_bind_int64(st.get(), 1, reply.id);
        sqlite3_bind_int64(st.get(), 2, reply.parent_tweet_id);
        sqlite3_bind_int64(st.get(), 3, reply.parent_reply_id);
        sqlite3_bind_int64(st.get(), 4, reply.author_id);
        sqlite3_bind_text(st.get(), 5, reply.body.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(st.get(), 6, reply.created_at_ms);
        if (sqlite3_step(st.get()) != SQLITE_DONE) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
    }
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "UPDATE tweets SET reply_count = reply_count + 1 WHERE id = ?;",
                               -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, reply.parent_tweet_id);
            sqlite3_step(st.get());
        }
    }
    return tx.commit();
}

bool SqliteDb::insert_follow(int64_t follower_id, int64_t followee_id, int64_t now_ms, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    TxGuard tx(db_);
    if (!tx.active()) return false;
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "INSERT INTO follows (follower_id, followee_id, created_at_ms) VALUES (?, ?, ?);",
                               -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        sqlite3_bind_int64(st.get(), 1, follower_id);
        sqlite3_bind_int64(st.get(), 2, followee_id);
        sqlite3_bind_int64(st.get(), 3, now_ms);
        if (sqlite3_step(st.get()) != SQLITE_DONE) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
    }
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "UPDATE users SET following_count = following_count + 1 WHERE id = ?;",
                               -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, follower_id);
            sqlite3_step(st.get());
        }
    }
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "UPDATE users SET followers_count = followers_count + 1 WHERE id = ?;",
                               -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, followee_id);
            sqlite3_step(st.get());
        }
    }
    return tx.commit();
}

bool SqliteDb::delete_follow(int64_t follower_id, int64_t followee_id, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    TxGuard tx(db_);
    if (!tx.active()) return false;
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "DELETE FROM follows WHERE follower_id = ? AND followee_id = ?;",
                               -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        sqlite3_bind_int64(st.get(), 1, follower_id);
        sqlite3_bind_int64(st.get(), 2, followee_id);
        if (sqlite3_step(st.get()) != SQLITE_DONE) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
    }
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "UPDATE users SET following_count = MAX(0, following_count - 1) WHERE id = ?;",
                               -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, follower_id);
            sqlite3_step(st.get());
        }
    }
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "UPDATE users SET followers_count = MAX(0, followers_count - 1) WHERE id = ?;",
                               -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, followee_id);
            sqlite3_step(st.get());
        }
    }
    return tx.commit();
}

bool SqliteDb::insert_notification(const models::NotificationRecord& n, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    const char* sql = R"SQL(
        INSERT INTO notifications (id, recipient_user_id, actor_user_id, actor_handle, kind, target_tweet_id, excerpt, created_at_ms, is_mention, is_read)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?);
    )SQL";
    StmtGuard st;
    if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    sqlite3_bind_int64(st.get(), 1, n.id);
    sqlite3_bind_int64(st.get(), 2, n.recipient_user_id);
    sqlite3_bind_int64(st.get(), 3, n.actor_user_id);
    sqlite3_bind_text(st.get(), 4, n.actor_handle.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(st.get(), 5, static_cast<int>(n.kind));
    sqlite3_bind_int64(st.get(), 6, n.target_tweet_id);
    sqlite3_bind_text(st.get(), 7, n.excerpt.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(st.get(), 8, n.created_at_ms);
    sqlite3_bind_int(st.get(), 9, n.is_mention ? 1 : 0);
    sqlite3_bind_int(st.get(), 10, n.is_read ? 1 : 0);
    if (sqlite3_step(st.get()) != SQLITE_DONE) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    return true;
}

bool SqliteDb::mark_notification_read(int64_t user_id, int64_t notif_id, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    StmtGuard st;
    if (sqlite3_prepare_v2(db_, "UPDATE notifications SET is_read = 1 WHERE id = ? AND recipient_user_id = ?;",
                           -1, st.addr(), nullptr) != SQLITE_OK) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    sqlite3_bind_int64(st.get(), 1, notif_id);
    sqlite3_bind_int64(st.get(), 2, user_id);
    return sqlite3_step(st.get()) == SQLITE_DONE;
}

bool SqliteDb::mark_all_notifications_read(int64_t user_id, std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    StmtGuard st;
    if (sqlite3_prepare_v2(db_, "UPDATE notifications SET is_read = 1 WHERE recipient_user_id = ?;",
                           -1, st.addr(), nullptr) != SQLITE_OK) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    sqlite3_bind_int64(st.get(), 1, user_id);
    return sqlite3_step(st.get()) == SQLITE_DONE;
}

bool SqliteDb::ensure_conversation(int64_t user_a,
                                     int64_t user_b,
                                     int64_t now_ms,
                                     int64_t& out_conversation_id,
                                     std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    const int64_t lo = std::min(user_a, user_b);
    const int64_t hi = std::max(user_a, user_b);
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "SELECT id FROM conversations WHERE user_a_id = ? AND user_b_id = ? LIMIT 1;",
                               -1, st.addr(), nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(st.get(), 1, lo);
            sqlite3_bind_int64(st.get(), 2, hi);
            if (sqlite3_step(st.get()) == SQLITE_ROW) {
                out_conversation_id = sqlite3_column_int64(st.get(), 0);
                return true;
            }
        }
    }
    {
        StmtGuard st;
        if (sqlite3_prepare_v2(db_, "INSERT INTO conversations (user_a_id, user_b_id, created_at_ms) VALUES (?, ?, ?);",
                               -1, st.addr(), nullptr) != SQLITE_OK) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        sqlite3_bind_int64(st.get(), 1, lo);
        sqlite3_bind_int64(st.get(), 2, hi);
        sqlite3_bind_int64(st.get(), 3, now_ms);
        if (sqlite3_step(st.get()) != SQLITE_DONE) {
            err_out = sqlite3_errmsg(db_);
            return false;
        }
        out_conversation_id = sqlite3_last_insert_rowid(db_);
        return true;
    }
}

bool SqliteDb::get_user_conversations(int64_t user_id,
                                      std::vector<std::pair<int64_t, int64_t>>& out_conv_and_peer,
                                      std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    const char* sql = "SELECT id, user_a_id, user_b_id FROM conversations WHERE user_a_id = ? OR user_b_id = ? ORDER BY id DESC;";
    StmtGuard st;
    if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    sqlite3_bind_int64(st.get(), 1, user_id);
    sqlite3_bind_int64(st.get(), 2, user_id);
    while (sqlite3_step(st.get()) == SQLITE_ROW) {
        const int64_t cid = sqlite3_column_int64(st.get(), 0);
        const int64_t ua = sqlite3_column_int64(st.get(), 1);
        const int64_t ub = sqlite3_column_int64(st.get(), 2);
        out_conv_and_peer.emplace_back(cid, ua == user_id ? ub : ua);
    }
    return true;
}

bool SqliteDb::get_conversation_by_id(int64_t conv_id,
                                      int64_t& out_user_a,
                                      int64_t& out_user_b,
                                      std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    StmtGuard st;
    if (sqlite3_prepare_v2(db_, "SELECT user_a_id, user_b_id FROM conversations WHERE id = ? LIMIT 1;",
                           -1, st.addr(), nullptr) != SQLITE_OK) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    sqlite3_bind_int64(st.get(), 1, conv_id);
    if (sqlite3_step(st.get()) != SQLITE_ROW) return false;
    out_user_a = sqlite3_column_int64(st.get(), 0);
    out_user_b = sqlite3_column_int64(st.get(), 1);
    return true;
}

bool SqliteDb::insert_message(int64_t conversation_id,
                              const models::MessageRecord& msg,
                              std::string& err_out) {
    std::lock_guard<std::mutex> lk(db_mutex_);
    const char* sql = "INSERT INTO messages (id, conversation_id, sender_id, recipient_id, body, sent_at_ms, delivered) VALUES (?, ?, ?, ?, ?, ?, ?);";
    StmtGuard st;
    if (sqlite3_prepare_v2(db_, sql, -1, st.addr(), nullptr) != SQLITE_OK) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    sqlite3_bind_int64(st.get(), 1, msg.id);
    sqlite3_bind_int64(st.get(), 2, conversation_id);
    sqlite3_bind_int64(st.get(), 3, msg.sender_id);
    sqlite3_bind_int64(st.get(), 4, msg.recipient_id);
    sqlite3_bind_text(st.get(), 5, msg.body.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(st.get(), 6, msg.sent_at_ms);
    sqlite3_bind_int(st.get(), 7, msg.delivered ? 1 : 0);
    if (sqlite3_step(st.get()) != SQLITE_DONE) {
        err_out = sqlite3_errmsg(db_);
        return false;
    }
    return true;
}

}  // namespace xclone::database
