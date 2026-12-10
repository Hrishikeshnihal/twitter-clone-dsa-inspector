#pragma once

#include "../models/domain_models.hpp"

#include <cstdint>
#include <vector>

namespace xclone::repositories {

/**
 * @brief Persistence contract for Phase 3 SQLite integration.
 *
 * Phase 2 C++ services execute all business logic and DSA operations in memory
 * and invoke optional persistence hooks without bypassing C++ structures.
 */
class IUserPersistence {
public:
    virtual ~IUserPersistence() = default;
    virtual bool save_user(const models::UserRecord& user) = 0;
    virtual std::vector<models::UserRecord> load_all_users() = 0;
};

class ITweetPersistence {
public:
    virtual ~ITweetPersistence() = default;
    virtual bool save_tweet(const models::TweetRecord& tweet) = 0;
    virtual bool mark_tweet_deleted(int64_t tweet_id) = 0;
    virtual std::vector<models::TweetRecord> load_all_tweets() = 0;
};

class IInteractionPersistence {
public:
    virtual ~IInteractionPersistence() = default;
    virtual bool save_like(int64_t user_id, int64_t tweet_id) = 0;
    virtual bool remove_like(int64_t user_id, int64_t tweet_id) = 0;
    virtual bool save_bookmark(int64_t user_id, int64_t tweet_id) = 0;
    virtual bool remove_bookmark(int64_t user_id, int64_t tweet_id) = 0;
    virtual bool save_follow(int64_t follower_id, int64_t followee_id) = 0;
    virtual bool remove_follow(int64_t follower_id, int64_t followee_id) = 0;
};

}  // namespace xclone::repositories
