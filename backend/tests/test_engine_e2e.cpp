#include "services/twitter_engine.hpp"

#include <cstdlib>
#define CHECK(expr) do { if (!(expr)) { std::cerr << "CHECK FAILED: " << #expr << " at " << __FILE__ << ":" << __LINE__ << "\n"; std::exit(1); } } while (false)

#include <iostream>
#include <string>

using namespace xclone::models;
using namespace xclone::services;

int main() {
    TwitterEngine engine;
    std::string err;

    // 1. Register multiple users
    UserRecord ada, alan, grace, donald;
    CHECK(engine.register_user("ada_lovelace", "Ada Lovelace", "ada@zeal.edu", "Password123", "Math & Code", true, ada, err));
    CHECK(engine.register_user("alan_turing", "Alan Turing", "alan@zeal.edu", "Password123", "Computability", true, alan, err));
    CHECK(engine.register_user("grace_hopper", "Grace Hopper", "grace@zeal.edu", "Password123", "Compilers", true, grace, err));
    CHECK(engine.register_user("donald_knuth", "Donald Knuth", "knuth@zeal.edu", "Password123", "TAOCP", true, donald, err));

    // Verify plaintext password is NOT stored
    CHECK(ada.password_hash != "Password123");
    CHECK(!ada.password_hash.empty());

    // Duplicate handle rejected
    UserRecord dup;
    CHECK(!engine.register_user("ada_lovelace", "Fake Ada", "f@zeal.edu", "Password123", "", false, dup, err));

    // BST alphabetical directory & Binary Search exact lookup
    const auto alpha = engine.list_users_alphabetical_bst();
    CHECK(alpha.size() == 4);
    CHECK(alpha[0].handle == "ada_lovelace");
    CHECK(alpha[1].handle == "alan_turing");
    CHECK(alpha[2].handle == "donald_knuth");
    CHECK(alpha[3].handle == "grace_hopper");

    UserRecord found_bin;
    CHECK(engine.search_user_exact_binary("grace_hopper", found_bin));
    CHECK(found_bin.id == grace.id);
    CHECK((engine.suggest_usernames_bst("a").size() == 2));

    // 2. Follow relationships + self-follow & duplicate prevention + recommendations
    const int64_t t0 = 1796223600000LL;
    CHECK(!engine.follow_user(ada.id, ada.id, t0, err));  // self-follow prevented
    CHECK(engine.follow_user(ada.id, alan.id, t0, err));
    CHECK(!engine.follow_user(ada.id, alan.id, t0, err));  // duplicate follow prevented
    CHECK(engine.follow_user(alan.id, grace.id, t0, err));
    CHECK(engine.follow_user(alan.id, donald.id, t0, err));

    const auto recs = engine.get_account_recommendations(ada.id);
    CHECK(recs.size() == 2);
    UserRecord rotated;
    CHECK(engine.rotate_next_recommended_user(rotated));

    // 3. Tweet creation, deletion, unauthorized delete guard, and undo restoration
    TweetRecord tw1, tw2, tw3;
    CHECK(engine.create_tweet(ada.id, "Exploring #DataStructures with #CPP", "", t0 + 1000, tw1, err));
    CHECK(engine.create_tweet(alan.id, "Benchmarking #CPP sorting algorithms", "", t0 + 2000, tw2, err));
    CHECK(engine.create_tweet(grace.id, "Building #Compilers in C++17", "", t0 + 3000, tw3, err));

    // Unauthorized delete by Alan on Ada's tweet
    CHECK(!engine.delete_tweet(alan.id, tw1.id, err));
    // Authorized delete by Ada + Undo restoration
    CHECK(engine.delete_tweet(ada.id, tw1.id, err));
    CHECK(engine.get_chronological_timeline().size() == 2);
    // Alan cannot undo Ada's deleted tweet
    TweetRecord alan_undo;
    CHECK(!engine.undo_last_delete(alan.id, alan_undo, err));
    // Ada restores her deleted tweet
    TweetRecord restored;
    CHECK(engine.undo_last_delete(ada.id, restored, err));
    CHECK(restored.id == tw1.id);
    CHECK(engine.get_chronological_timeline().size() == 3);

    // 4. Likes & Bookmarks duplicate prevention
    CHECK(engine.like_tweet(alan.id, tw1.id, t0 + 4000, err));
    CHECK(!engine.like_tweet(alan.id, tw1.id, t0 + 4000, err));  // duplicate prevented
    CHECK(engine.has_liked(alan.id, tw1.id));

    CHECK(engine.bookmark_tweet(alan.id, tw1.id, err));
    CHECK(!engine.bookmark_tweet(alan.id, tw1.id, err));
    CHECK(engine.has_bookmarked(alan.id, tw1.id));

    // 5. Replies (Singly Linked List)
    ReplyRecord rep1;
    CHECK(engine.add_reply(grace.id, tw1.id, 0, "Great post Ada!", t0 + 5000, rep1, err));
    CHECK(engine.get_replies_for_tweet(tw1.id).size() == 1);

    // 6. Trending hashtags (Priority Queue)
    const auto trends = engine.get_trending_hashtags(t0 + 6000);
    CHECK(!trends.empty());
    CHECK(trends[0].tag == "cpp");
    CHECK(trends[0].count == 2);

    // 7. Notifications (Linear Queue -> per-user list)
    CHECK(engine.pending_notification_count() >= 3);
    NotificationRecord notif;
    while (engine.process_next_notification(notif)) {}
    CHECK(!engine.get_user_notifications(ada.id).empty());

    // 8. Messages (Linked Queue delivery decoupled from conversation history)
    MessageRecord queued_msg, delivered_msg;
    CHECK(engine.queue_message(ada.id, alan.id, "See you at the exhibition!", t0 + 7000, queued_msg, err));
    CHECK(!queued_msg.delivered);
    CHECK(engine.get_conversation_history(ada.id, alan.id).empty());
    CHECK(engine.deliver_next_message(delivered_msg));
    CHECK(delivered_msg.delivered);
    CHECK(engine.get_conversation_history(ada.id, alan.id).size() == 1);

    // 9. Search Deque, Sorting Comparison, Engagement Matrix, and Instrumentation
    engine.record_search_history(ada.id, "#CPP");
    engine.record_search_history(ada.id, "@alan_turing");
    CHECK(engine.get_recent_searches(ada.id).size() == 2);
    CHECK(engine.compare_sorting_algorithms().size() == 5);
    CHECK(engine.get_total_engagement() >= 5);
    CHECK(!engine.get_recent_dsa_events().empty());

    const auto events = engine.get_recent_dsa_events();
    for (size_t i = 0; i < events.size() && i < 4; ++i) {
        const auto& ev = events[i];
        std::cout << "[DSA_EVENT seq=" << ev.seq
                  << " unit=\"" << ev.syllabus_unit
                  << "\" struct=\"" << ev.structure_name
                  << "\" op=\"" << ev.operation
                  << "\" algo=\"" << ev.algorithm
                  << "\" size=" << ev.structure_size
                  << " duration_ns=" << ev.duration_ns
                  << " complexity=\"" << ev.time_complexity << "\"] "
                  << ev.summary << "\n";
    }

    // 10. Multi-stage operation grouping, actor filtering, and transaction-safe tracing
    {
        std::vector<xclone::instrumentation::DsaEvent> streamed;
        engine.set_dsa_event_listener([&](const xclone::instrumentation::DsaEvent& e) {
            streamed.push_back(e);
        });

        // 10a. Rollback must not publish to buffer or WebSocket listener
        const size_t before_rb_buf = engine.get_recent_dsa_events().size();
        const size_t before_rb_ws = streamed.size();
        engine.begin_dsa_tx();
        TweetRecord rb_tweet;
        CHECK(engine.create_tweet(ada.id, "Rolled back #GhostTag", "", t0 + 8000, rb_tweet, err));
        engine.rollback_dsa_tx();
        CHECK(engine.get_recent_dsa_events().size() == before_rb_buf);
        CHECK(streamed.size() == before_rb_ws);

        // 10b. Commit publishes 3 correlated stages sharing one operation_id and actor_handle
        engine.begin_dsa_tx();
        TweetRecord ok_tweet;
        CHECK(engine.create_tweet(ada.id, "Committed #GroupTest", "", t0 + 9000, ok_tweet, err));
        engine.commit_dsa_tx();
        CHECK(streamed.size() == before_rb_ws + 3);
        const auto& s1 = streamed[before_rb_ws];
        const auto& s2 = streamed[before_rb_ws + 1];
        const auto& s3 = streamed[before_rb_ws + 2];
        CHECK(s1.operation == "create_tweet");
        CHECK(s2.operation == "create_tweet_hash");
        CHECK(s3.operation == "trending_update");
        CHECK(s1.operation_id != 0);
        CHECK(s1.operation_id == s2.operation_id);
        CHECK(s2.operation_id == s3.operation_id);
        CHECK(s1.actor_handle == "ada_lovelace");
        CHECK(s2.actor_handle == "ada_lovelace");
        CHECK(s3.actor_handle == "ada_lovelace");

        // 10c. Subsequent unrelated tweet gets a distinct operation_id
        TweetRecord next_tweet;
        CHECK(engine.create_tweet(alan.id, "Unrelated post", "", t0 + 10000, next_tweet, err));
        CHECK(streamed.back().operation_id != s1.operation_id);
        CHECK(streamed.back().actor_handle == "alan_turing");
        engine.set_dsa_event_listener(nullptr);
    }

    std::cout << "All End-to-End TwitterEngine tests passed!\n";
    return 0;
}
