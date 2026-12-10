#include "database/sqlite_db.hpp"
#include "security/crypto_service.hpp"
#include "services/twitter_engine.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#define CHECK(expr)                                                                         \
    do {                                                                                    \
        if (!(expr)) {                                                                      \
            std::cerr << "CHECK FAILED: " << #expr << " at " << __FILE__ << ":" << __LINE__ \
                      << "\n";                                                              \
            std::exit(1);                                                                   \
        }                                                                                   \
    } while (false)

using namespace xclone;

namespace {

int64_t now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

void test_argon2_and_sessions(database::SqliteDb& db, services::TwitterEngine& engine) {
    std::string hash;
    CHECK(security::CryptoService::hash_password_argon2id("StrongPass#2026", hash));
    CHECK(hash.rfind("$argon2id$", 0) == 0);
    CHECK(security::CryptoService::verify_password_argon2id("StrongPass#2026", hash));
    CHECK(!security::CryptoService::verify_password_argon2id("WrongPass", hash));

    models::UserRecord u1, u2;
    std::string err;
    CHECK(engine.register_user("alice_zeal", "Alice Zeal", "alice@zeal.edu", hash, "Student", true, u1, err));
    u1.created_at_ms = now_ms();
    CHECK(db.insert_user_with_credentials(u1, hash, err));

    // SQL injection attempt in handle/bio should be safely bound, not executed
    std::string bob_hash;
    CHECK(security::CryptoService::hash_password_argon2id("BobPass#2026", bob_hash));
    CHECK(engine.register_user("bob_zeal", "Bob'; DROP TABLE users;--", "bob@zeal.edu", bob_hash, "Bio", false, u2, err));
    u2.created_at_ms = now_ms();
    CHECK(db.insert_user_with_credentials(u2, bob_hash, err));

    std::string raw_tok, tok_hash;
    CHECK(security::CryptoService::generate_session_token(raw_tok));
    CHECK(raw_tok.size() == 64);
    CHECK(security::CryptoService::sha256_hex(raw_tok, tok_hash));
    CHECK(tok_hash != raw_tok);

    const int64_t t = now_ms();
    CHECK(db.create_session(tok_hash, u1.id, t, t + 60000, err));
    int64_t uid_out = 0;
    CHECK(db.validate_session(tok_hash, t + 1000, uid_out));
    CHECK(uid_out == u1.id);
    // Expired session rejected
    CHECK(!db.validate_session(tok_hash, t + 120000, uid_out));
    // Revoked session rejected
    CHECK(db.revoke_session(tok_hash));
    CHECK(!db.validate_session(tok_hash, t + 1000, uid_out));
}

void test_persistence_across_restart(const std::string& db_path) {
    {
        database::SqliteDb db(db_path);
        std::string err;
        CHECK(db.open_and_migrate(err));
        services::TwitterEngine engine;
        CHECK(db.load_into_engine(engine, err));

        models::UserRecord alice, bob;
        CHECK(engine.find_user_by_handle("alice_zeal", alice));
        CHECK(engine.find_user_by_handle("bob_zeal", bob));

        models::TweetRecord tw;
        CHECK(engine.create_tweet(alice.id, "Persisted #DSA tweet!", "", now_ms(), tw, err));
        CHECK(db.insert_tweet(tw, {"dsa"}, err));

        CHECK(engine.like_tweet(bob.id, tw.id, now_ms(), err));
        CHECK(db.insert_like(bob.id, tw.id, now_ms(), err));

        models::ReplyRecord rep;
        CHECK(engine.add_reply(bob.id, tw.id, 0, "Nice post Alice!", now_ms(), rep, err));
        CHECK(db.insert_reply(rep, err));
    }

    // Simulated server restart: fresh SqliteDb + fresh TwitterEngine
    {
        database::SqliteDb db2(db_path);
        std::string err;
        CHECK(db2.open_and_migrate(err));
        services::TwitterEngine engine2;
        CHECK(db2.load_into_engine(engine2, err));

        CHECK(engine2.user_count() == 2);
        CHECK(engine2.tweet_count() == 1);

        const auto feed = engine2.get_chronological_timeline();
        CHECK(feed.size() == 1);
        CHECK(feed[0].body == "Persisted #DSA tweet!");
        CHECK(feed[0].like_count == 1);
        CHECK(feed[0].reply_count == 1);

        models::UserRecord bob;
        CHECK(engine2.find_user_by_handle("bob_zeal", bob));
        CHECK(engine2.has_liked(bob.id, feed[0].id));
        CHECK(engine2.get_replies_for_tweet(feed[0].id).size() == 1);
    }
}

void test_concurrent_engine_mutations() {
    services::TwitterEngine engine;
    std::string err;
    models::UserRecord u;
    CHECK(engine.register_user("concurrent_u", "Concurrent User", "c@zeal.edu", "PassWord123", "", false, u, err));

    std::vector<std::thread> threads;
    for (int i = 0; i < 4; ++i) {
        threads.emplace_back([&, i]() {
            for (int j = 0; j < 25; ++j) {
                models::TweetRecord t;
                std::string terr;
                engine.create_tweet(u.id, "Thread " + std::to_string(i) + " msg " + std::to_string(j),
                                    "", now_ms() + j, t, terr);
            }
        });
    }
    for (auto& th : threads) th.join();
    CHECK(engine.tweet_count() == 100);
}

}  // namespace

int main() {
    const std::string temp_db = "test_phase3_temp.db";
    std::error_code ec;
    std::filesystem::remove(temp_db, ec);

    {
        database::SqliteDb db(temp_db);
        std::string err;
        CHECK(db.open_and_migrate(err));
        services::TwitterEngine engine;
        test_argon2_and_sessions(db, engine);
    }

    test_persistence_across_restart(temp_db);
    test_concurrent_engine_mutations();

    std::filesystem::remove(temp_db, ec);
    std::filesystem::remove(temp_db + "-wal", ec);
    std::filesystem::remove(temp_db + "-shm", ec);

    std::cout << "All Phase 3 Integration Tests (Argon2id, Sessions, Persistence, Concurrency) passed!\n";
    return 0;
}
