#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace xclone::models {

struct UserRecord {
    int64_t id = 0;
    std::string handle;       // normalized lowercase handle (without '@')
    std::string display_name;
    std::string email;
    std::string password_hash;  // Never store plaintext passwords
    std::string bio;
    bool verified = false;
    int64_t followers_count = 0;
    int64_t following_count = 0;
    int64_t created_at_ms = 0;
};

struct TweetRecord {
    int64_t id = 0;
    int64_t author_id = 0;
    std::string author_handle;
    std::string author_name;
    bool author_verified = false;
    std::string body;
    std::string media_label;
    int64_t created_at_ms = 0;
    int64_t reply_count = 0;
    int64_t repost_count = 0;
    int64_t like_count = 0;
    int64_t view_count = 1;
    bool is_reply = false;
    int64_t parent_tweet_id = 0;
};

struct ReplyRecord {
    int64_t id = 0;
    int64_t parent_tweet_id = 0;
    int64_t parent_reply_id = 0;  // 0 if direct reply to tweet
    int64_t author_id = 0;
    std::string author_handle;
    std::string body;
    int64_t created_at_ms = 0;
};

enum class NotificationKind { Like, Follow, Reply, Repost };

struct NotificationRecord {
    int64_t id = 0;
    int64_t recipient_user_id = 0;
    int64_t actor_user_id = 0;
    std::string actor_handle;
    NotificationKind kind = NotificationKind::Like;
    int64_t target_tweet_id = 0;
    std::string excerpt;
    int64_t created_at_ms = 0;
    bool is_mention = false;
    bool is_read = false;
};

struct MessageRecord {
    int64_t id = 0;
    int64_t sender_id = 0;
    int64_t recipient_id = 0;
    std::string body;
    int64_t sent_at_ms = 0;
    bool delivered = false;
};

struct HashtagTrendRecord {
    std::string tag;  // lowercase without '#'
    int64_t count = 0;
    int64_t last_updated_ms = 0;
    double score = 0.0;
};

struct RankedTweetRecord {
    TweetRecord tweet;
    double score = 0.0;
};

struct DeletedTweetUndoEntry {
    TweetRecord tweet;
    std::vector<std::string> hashtags;
};

struct RecommendationItem {
    UserRecord user;
    size_t mutual_connections = 0;
};

struct SortingComparisonRow {
    std::string algorithm;
    size_t count = 0;
    size_t comparisons = 0;
    size_t swaps = 0;
    size_t moves = 0;
    int64_t duration_ns = 0;
    std::string best_case;
    std::string average_case;
    std::string worst_case;
    std::string space_complexity;
    bool stable = false;
};

}  // namespace xclone::models
