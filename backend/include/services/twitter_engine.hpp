#pragma once

#include "../algorithms/searching/search_algorithms.hpp"
#include "../algorithms/sorting/sort_algorithms.hpp"
#include "../instrumentation/dsa_event.hpp"
#include "../models/domain_models.hpp"
#include "../repositories/persistence_interfaces.hpp"
#include "../structures/arrays/dynamic_array.hpp"
#include "../structures/arrays/engagement_matrix.hpp"
#include "../structures/hashing/hash_table_chaining.hpp"
#include "../structures/hashing/hash_table_linear_probing.hpp"
#include "../structures/linked_lists/circular_linked_list.hpp"
#include "../structures/linked_lists/doubly_linked_list.hpp"
#include "../structures/linked_lists/singly_linked_list.hpp"
#include "../structures/queues/circular_queue.hpp"
#include "../structures/queues/deque.hpp"
#include "../structures/queues/linear_queue.hpp"
#include "../structures/queues/linked_queue.hpp"
#include "../structures/queues/priority_queue.hpp"
#include "../structures/stacks/array_stack.hpp"
#include "../structures/stacks/linked_stack.hpp"
#include "../structures/trees/array_binary_tree.hpp"
#include "../structures/trees/binary_search_tree.hpp"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace xclone::services {

struct EngagementWeights {
    double recency_weight = 1.0;
    double like_weight = 2.0;
    double repost_weight = 3.0;
    double reply_weight = 2.5;
};

/**
 * @brief Integrated Phase 2 C++ Data Structures Engine for the Twitter/X clone.
 *
 * Concurrency boundary: All public methods acquire `engine_mutex_` so Phase 3
 * Crow HTTP/WebSocket handlers can safely invoke the engine from worker threads.
 */
class TwitterEngine {
public:
    explicit TwitterEngine(
        repositories::IUserPersistence* user_persistence = nullptr,
        repositories::ITweetPersistence* tweet_persistence = nullptr,
        repositories::IInteractionPersistence* interaction_persistence = nullptr);

    ~TwitterEngine();

    TwitterEngine(const TwitterEngine&) = delete;
    TwitterEngine& operator=(const TwitterEngine&) = delete;

    // --- Users & Directory (Hash Table, BST, DynamicArray + Binary Search) ---
    bool register_user(const std::string& handle,
                       const std::string& display_name,
                       const std::string& email,
                       const std::string& raw_password,
                       const std::string& bio,
                       bool verified,
                       models::UserRecord& out_user,
                       std::string& err_out);

    bool find_user_by_id(int64_t user_id, models::UserRecord& out_user) const;
    bool find_user_by_handle(const std::string& handle, models::UserRecord& out_user) const;
    bool find_user_by_email(const std::string& email, models::UserRecord& out_user) const;
    bool update_user_profile(int64_t user_id,
                             const std::string& display_name,
                             const std::string& bio,
                             models::UserRecord& out_user,
                             std::string& err_out);
    bool search_user_exact_binary(const std::string& handle,
                                  models::UserRecord& out_user,
                                  dsa::SearchResult* metrics_out = nullptr) const;
    std::vector<models::UserRecord> list_users_alphabetical_bst() const;
    std::vector<std::string> suggest_usernames_bst(const std::string& prefix, size_t limit = 8) const;

    // Expose BST traversals for DSA Inspector
    std::vector<std::string> get_bst_inorder_handles() const;
    std::vector<std::string> get_bst_preorder_handles() const;
    std::vector<std::string> get_bst_postorder_handles() const;
    size_t get_bst_height() const;

    // --- Tweets & Undo Stack (Doubly Linked List, Hash Table, LinkedStack) ---
    bool create_tweet(int64_t author_id,
                      const std::string& body,
                      const std::string& media_label,
                      int64_t timestamp_ms,
                      models::TweetRecord& out_tweet,
                      std::string& err_out);

    bool delete_tweet(int64_t requester_user_id, int64_t tweet_id, std::string& err_out);
    bool undo_last_delete(int64_t requester_user_id,
                          models::TweetRecord& restored_tweet,
                          std::string& err_out);
    bool get_tweet_by_id(int64_t tweet_id, models::TweetRecord& out_tweet) const;

    // --- Timelines & Sorting (Merge Sort, Quick Sort, Priority Queue) ---
    std::vector<models::TweetRecord> get_chronological_timeline() const;
    std::vector<models::TweetRecord> get_following_timeline(int64_t user_id) const;
    std::vector<models::RankedTweetRecord> get_for_you_timeline(
        int64_t now_ms,
        const EngagementWeights& weights = EngagementWeights{}) const;
    std::vector<models::TweetRecord> get_top_engaged_tweets() const;
    std::vector<models::SortingComparisonRow> compare_sorting_algorithms() const;

    // --- Searching & Recent Search History (Linear Search, Deque) ---
    std::vector<models::TweetRecord> search_tweets_linear(
        const std::string& query,
        dsa::SearchResult* metrics_out = nullptr) const;
    void record_search_history(int64_t user_id, const std::string& query);
    std::vector<std::string> get_recent_searches(int64_t user_id) const;
    bool pop_oldest_search(int64_t user_id, std::string& out_query);

    // --- Likes, Reposts & Bookmarks (Hash Table with unique composite keys) ---
    bool like_tweet(int64_t user_id, int64_t tweet_id, int64_t now_ms, std::string& err_out);
    bool unlike_tweet(int64_t user_id, int64_t tweet_id, std::string& err_out);
    bool has_liked(int64_t user_id, int64_t tweet_id) const;

    bool repost_tweet(int64_t user_id, int64_t tweet_id, int64_t now_ms, std::string& err_out);
    bool unrepost_tweet(int64_t user_id, int64_t tweet_id, std::string& err_out);
    bool has_reposted(int64_t user_id, int64_t tweet_id) const;

    bool bookmark_tweet(int64_t user_id, int64_t tweet_id, std::string& err_out);
    bool unbookmark_tweet(int64_t user_id, int64_t tweet_id, std::string& err_out);
    bool has_bookmarked(int64_t user_id, int64_t tweet_id) const;
    std::vector<models::TweetRecord> get_user_bookmarks(int64_t user_id) const;

    // --- Replies (Singly Linked List) ---
    bool add_reply(int64_t author_id,
                   int64_t parent_tweet_id,
                   int64_t parent_reply_id,
                   const std::string& body,
                   int64_t now_ms,
                   models::ReplyRecord& out_reply,
                   std::string& err_out);
    std::vector<models::ReplyRecord> get_replies_for_tweet(int64_t tweet_id) const;

    // --- Followers, Following & Recommendations (Singly + Circular Linked List) ---
    bool follow_user(int64_t follower_id, int64_t followee_id, int64_t now_ms, std::string& err_out);
    bool unfollow_user(int64_t follower_id, int64_t followee_id, std::string& err_out);
    std::vector<models::UserRecord> get_followers(int64_t user_id) const;
    std::vector<models::UserRecord> get_following(int64_t user_id) const;
    size_t count_mutual_connections(int64_t user_a, int64_t user_b) const;
    std::vector<models::RecommendationItem> get_account_recommendations(int64_t user_id, size_t limit = 5);
    bool rotate_next_recommended_user(models::UserRecord& out_user);

    // --- Trending Hashtags (Hash Table + Sorted Priority Queue) ---
    std::vector<models::HashtagTrendRecord> get_trending_hashtags(
        int64_t now_ms,
        int64_t window_ms = 24LL * 3600LL * 1000LL,
        size_t limit = 10);

    // --- Notifications (Linear Queue + per-user Singly Linked List) ---
    bool process_next_notification(models::NotificationRecord& out_notification);
    size_t pending_notification_count() const;
    std::vector<models::NotificationRecord> get_user_notifications(int64_t user_id) const;
    bool mark_notification_read(int64_t user_id, int64_t notification_id);
    size_t mark_all_notifications_read(int64_t user_id);

    // --- Direct Messages (Linked Queue for delivery + Singly Linked List for history) ---
    bool queue_message(int64_t sender_id,
                       int64_t recipient_id,
                       const std::string& body,
                       int64_t now_ms,
                       models::MessageRecord& out_msg,
                       std::string& err_out);
    bool deliver_next_message(models::MessageRecord& out_delivered);
    size_t pending_message_count() const;
    std::vector<models::MessageRecord> get_conversation_history(int64_t user_a, int64_t user_b) const;

    // --- Engagement Analytics (Unit I Static 2D Array) ---
    uint64_t get_engagement_at(size_t day_of_week, size_t hour_of_day) const;
    uint64_t get_total_engagement() const;

    // --- Instrumentation & Inspector Snapshots ---
    std::vector<instrumentation::DsaEvent> get_recent_dsa_events() const;
    size_t user_count() const;
    size_t tweet_count() const;
    size_t undo_stack_size(int64_t user_id) const;

    struct OverviewStats {
        size_t users = 0;
        size_t tweets = 0;
        size_t bst_nodes = 0;
        size_t bst_height = 0;
        size_t sorted_users_capacity = 0;
        double hash_users_load_factor = 0.0;
        double hash_tweets_load_factor = 0.0;
        size_t pending_notifications = 0;
        size_t pending_messages = 0;
        size_t dsa_events_buffered = 0;
        uint64_t total_engagement = 0;
    };
    OverviewStats get_overview_stats() const;
    std::vector<std::string> get_timeline_node_links(size_t limit = 20) const;

    // --- Startup Reconstruction from Persistent SQLite Storage ---
    void reconstruct_user(const models::UserRecord& user);
    void reconstruct_tweet(const models::TweetRecord& tweet);
    void reconstruct_like(int64_t user_id, int64_t tweet_id);
    void reconstruct_repost(int64_t user_id, int64_t tweet_id);
    void reconstruct_bookmark(int64_t user_id, int64_t tweet_id);
    void reconstruct_follow(int64_t follower_id, int64_t followee_id);
    void set_dsa_event_listener(instrumentation::InstrumentationRecorder::EventCallback cb) {
        recorder_.set_on_record(std::move(cb));
    }

    void begin_dsa_tx() const { recorder_.begin_tx(); }
    void commit_dsa_tx() const { recorder_.commit_tx(); }
    void rollback_dsa_tx() const { recorder_.rollback_tx(); }

    void reconstruct_reply(const models::ReplyRecord& reply);
    void reconstruct_notification(const models::NotificationRecord& notif);
    void reconstruct_message(const models::MessageRecord& msg);
    void reconstruct_engagement(int64_t timestamp_ms);
    void finalize_reconstruction();

private:
    mutable std::mutex engine_mutex_;

    repositories::IUserPersistence* user_persistence_;
    repositories::ITweetPersistence* tweet_persistence_;
    repositories::IInteractionPersistence* interaction_persistence_;

    int64_t next_user_id_ = 1;
    int64_t next_tweet_id_ = 1;
    int64_t next_reply_id_ = 1;
    int64_t next_notification_id_ = 1;
    int64_t next_message_id_ = 1;

    // Unit I: 1D DynamicArray (sorted user records for Binary Search) & 2D EngagementMatrix
    dsa::DynamicArray<models::UserRecord> sorted_users_;
    dsa::EngagementMatrix weekly_engagement_;

    // Unit II: Custom Hash Tables (Chaining for production indexes, Linear Probing for comparison)
    dsa::HashTableChaining<int64_t, models::UserRecord> users_by_id_;
    dsa::HashTableChaining<std::string, int64_t> user_id_by_handle_;
    dsa::HashTableLinearProbing<std::string, int64_t> user_id_by_handle_probe_;

    dsa::HashTableChaining<int64_t, dsa::DoublyLinkedList<models::TweetRecord>::Node*> tweet_node_by_id_;
    dsa::HashTableChaining<std::string, bool> likes_index_;
    dsa::HashTableChaining<std::string, bool> reposts_index_;
    dsa::HashTableChaining<std::string, bool> bookmarks_index_;
    dsa::HashTableChaining<std::string, bool> follow_edges_index_;
    dsa::HashTableChaining<std::string, models::HashtagTrendRecord> hashtag_stats_;

    // Unit III: Stacks (per-user undo LinkedStack + bounded navigation ArrayStack)
    dsa::HashTableChaining<int64_t, dsa::LinkedStack<models::DeletedTweetUndoEntry>*> undo_stacks_;
    dsa::ArrayStack<std::string> nav_history_;

    // Unit IV: Linked Lists
    dsa::DoublyLinkedList<models::TweetRecord> timeline_dll_;
    dsa::HashTableChaining<int64_t, dsa::SinglyLinkedList<int64_t>*> following_lists_;
    dsa::HashTableChaining<int64_t, dsa::SinglyLinkedList<int64_t>*> follower_lists_;
    dsa::HashTableChaining<int64_t, dsa::SinglyLinkedList<models::ReplyRecord>*> replies_by_tweet_;
    dsa::HashTableChaining<int64_t, dsa::SinglyLinkedList<models::NotificationRecord>*> user_notifications_;
    dsa::HashTableChaining<std::string, dsa::SinglyLinkedList<models::MessageRecord>*> conversation_history_;
    dsa::CircularLinkedList<int64_t> recommendation_wheel_;

    // Unit V: Queues
    dsa::LinearQueue<models::NotificationRecord> pending_notifications_;
    dsa::LinkedQueue<models::MessageRecord> pending_messages_;
    dsa::HashTableChaining<int64_t, dsa::Deque<std::string>*> search_history_by_user_;

    // Unit VI: Linked Binary Search Tree for username directory & prefix suggestions
    dsa::BinarySearchTree<std::string, int64_t> username_bst_;

    // Live DSA Instrumentation (backed by CircularQueue)
    mutable instrumentation::InstrumentationRecorder recorder_;

    static std::string normalize_handle(const std::string& raw);
    static std::string trim_copy(const std::string& s);
    static std::string hash_password_for_storage(const std::string& raw_password);
    static std::string composite_pair_key(int64_t a, int64_t b);
    static std::string conversation_key(int64_t a, int64_t b);
    static std::vector<std::string> extract_hashtags(const std::string& body);

    void record_engagement_event(int64_t timestamp_ms);
    void rebuild_sorted_users_array();
    void enqueue_notification(int64_t recipient_id,
                              int64_t actor_id,
                              const std::string& actor_handle,
                              models::NotificationKind kind,
                              int64_t target_tweet_id,
                              const std::string& excerpt,
                              int64_t now_ms,
                              bool is_mention);
    void update_hashtag_counts(const std::vector<std::string>& tags, int delta, int64_t now_ms);
    void refresh_recommendation_wheel(int64_t for_user_id);

    std::string build_dll_snapshot_json(size_t max_nodes = 8) const;
    std::string build_bst_snapshot_json(size_t max_nodes = 31) const;
    std::string build_trending_snapshot_json(int64_t now_ms, size_t max_items = 6) const;
};

}  // namespace xclone::services
