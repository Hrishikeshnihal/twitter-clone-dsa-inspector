#include "services/twitter_engine.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>

namespace xclone::services {

namespace {

struct HashtagLowerPriority {
    bool operator()(const models::HashtagTrendRecord& a,
                    const models::HashtagTrendRecord& b) const noexcept {
        if (a.score != b.score) {
            return a.score < b.score;
        }
        if (a.count != b.count) {
            return a.count < b.count;
        }
        return a.tag > b.tag;  // deterministic alphabetical tie-breaker
    }
};

struct TweetScoreLowerPriority {
    bool operator()(const models::RankedTweetRecord& a,
                    const models::RankedTweetRecord& b) const noexcept {
        if (a.score != b.score) {
            return a.score < b.score;
        }
        return a.tweet.id < b.tweet.id;
    }
};

}  // namespace

TwitterEngine::TwitterEngine(
    repositories::IUserPersistence* user_persistence,
    repositories::ITweetPersistence* tweet_persistence,
    repositories::IInteractionPersistence* interaction_persistence)
    : user_persistence_(user_persistence),
      tweet_persistence_(tweet_persistence),
      interaction_persistence_(interaction_persistence),
      nav_history_(32),
      pending_notifications_(256),
      recorder_(256) {}

TwitterEngine::~TwitterEngine() {
    undo_stacks_.for_each([](const int64_t&, dsa::LinkedStack<models::DeletedTweetUndoEntry>* stack) {
        delete stack;
    });
    following_lists_.for_each([](const int64_t&, dsa::SinglyLinkedList<int64_t>* list) {
        delete list;
    });
    follower_lists_.for_each([](const int64_t&, dsa::SinglyLinkedList<int64_t>* list) {
        delete list;
    });
    replies_by_tweet_.for_each([](const int64_t&, dsa::SinglyLinkedList<models::ReplyRecord>* list) {
        delete list;
    });
    user_notifications_.for_each([](const int64_t&, dsa::SinglyLinkedList<models::NotificationRecord>* list) {
        delete list;
    });
    conversation_history_.for_each([](const std::string&, dsa::SinglyLinkedList<models::MessageRecord>* list) {
        delete list;
    });
    search_history_by_user_.for_each([](const int64_t&, dsa::Deque<std::string>* dq) {
        delete dq;
    });
}

std::string TwitterEngine::trim_copy(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string TwitterEngine::normalize_handle(const std::string& raw) {
    std::string out = trim_copy(raw);
    if (!out.empty() && out.front() == '@') {
        out.erase(out.begin());
    }
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

std::string TwitterEngine::hash_password_for_storage(const std::string& raw_password) {
    // Educational salted FNV-1a digest so plaintext passwords are never stored.
    const std::string salted = "xclone_dsa_salt::" + raw_password;
    const size_t h1 = dsa::CustomHash::hash_key(salted);
    const size_t h2 = dsa::CustomHash::hash_key(salted + "_v2");
    std::ostringstream oss;
    oss << std::hex << h1 << ":" << h2;
    return oss.str();
}

std::string TwitterEngine::composite_pair_key(int64_t a, int64_t b) {
    return std::to_string(a) + ":" + std::to_string(b);
}

std::string TwitterEngine::conversation_key(int64_t a, int64_t b) {
    const int64_t lo = std::min(a, b);
    const int64_t hi = std::max(a, b);
    return std::to_string(lo) + "<->" + std::to_string(hi);
}

std::vector<std::string> TwitterEngine::extract_hashtags(const std::string& body) {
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
            if (!tag.empty()) {
                bool seen = false;
                for (const auto& existing : tags) {
                    if (existing == tag) {
                        seen = true;
                        break;
                    }
                }
                if (!seen) {
                    tags.push_back(std::move(tag));
                }
            }
            i = j;
        }
    }
    return tags;
}

void TwitterEngine::record_engagement_event(int64_t timestamp_ms) {
    const int64_t total_hours = (timestamp_ms >= 0 ? timestamp_ms : 0) / (3600LL * 1000LL);
    const size_t hour = static_cast<size_t>(total_hours % 24);
    const size_t day = static_cast<size_t>((total_hours / 24 + 4) % 7);  // epoch 1970-01-01 was Thursday (4)
    weekly_engagement_.record(day, hour, 1);
}

void TwitterEngine::rebuild_sorted_users_array() {
    sorted_users_.clear();
    username_bst_.inorder([&](const std::string&, const int64_t& uid) {
        const models::UserRecord* u = users_by_id_.find(uid);
        if (u != nullptr) {
            sorted_users_.push_back(*u);
        }
    });
}

bool TwitterEngine::register_user(const std::string& handle,
                                  const std::string& display_name,
                                  const std::string& email,
                                  const std::string& raw_password,
                                  const std::string& bio,
                                  bool verified,
                                  models::UserRecord& out_user,
                                  std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    instrumentation::ScopedNanoTimer timer;

    const std::string norm_handle = normalize_handle(handle);
    if (norm_handle.size() < 3 || norm_handle.size() > 15) {
        err_out = "Handle must be between 3 and 15 characters.";
        return false;
    }
    if (trim_copy(display_name).empty()) {
        err_out = "Display name cannot be empty.";
        return false;
    }
    if (raw_password.size() < 8) {
        err_out = "Password must be at least 8 characters.";
        return false;
    }
    if (user_id_by_handle_.contains(norm_handle)) {
        err_out = "Username @" + norm_handle + " is already taken.";
        return false;
    }

    models::UserRecord user;
    user.id = next_user_id_++;
    user.handle = norm_handle;
    user.display_name = trim_copy(display_name);
    user.email = trim_copy(email);
    user.password_hash = (raw_password.rfind("$argon2id$", 0) == 0)
                             ? raw_password
                             : hash_password_for_storage(raw_password);
    user.bio = trim_copy(bio);
    user.verified = verified;

    dsa::HashStats hstats;
    users_by_id_.insert_or_assign(user.id, user, &hstats);
    user_id_by_handle_.insert_or_assign(user.handle, user.id, &hstats);
    user_id_by_handle_probe_.insert_or_assign(user.handle, user.id, nullptr);
    username_bst_.insert(user.handle, user.id);

    following_lists_.insert_or_assign(user.id, new dsa::SinglyLinkedList<int64_t>());
    follower_lists_.insert_or_assign(user.id, new dsa::SinglyLinkedList<int64_t>());
    undo_stacks_.insert_or_assign(user.id, new dsa::LinkedStack<models::DeletedTweetUndoEntry>());
    user_notifications_.insert_or_assign(user.id, new dsa::SinglyLinkedList<models::NotificationRecord>());
    search_history_by_user_.insert_or_assign(user.id, new dsa::Deque<std::string>());

    rebuild_sorted_users_array();

    if (user_persistence_ != nullptr) {
        user_persistence_->save_user(user);
    }

    recorder_.record({
        0,
        "Unit II & Unit VI",
        "HashTableChaining + BinarySearchTree",
        "register_user",
        "Hash Insert + BST Insert",
        1,
        hstats.probes,
        0,
        1,
        hstats.collisions,
        0,
        0,
        "",
        users_by_id_.size(),
        timer.elapsed_ns(),
        "O(1) avg hash + O(h) BST",
        "O(1) per user",
        "",
        "users=" + std::to_string(users_by_id_.size()),
        "Registered @" + user.handle + " in hash index and BST directory",
    });

    out_user = user;
    return true;
}

bool TwitterEngine::find_user_by_id(int64_t user_id, models::UserRecord& out_user) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    const models::UserRecord* u = users_by_id_.find(user_id);
    if (u == nullptr) return false;
    out_user = *u;
    return true;
}

bool TwitterEngine::find_user_by_handle(const std::string& handle, models::UserRecord& out_user) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    const int64_t* uid = user_id_by_handle_.find(normalize_handle(handle));
    if (uid == nullptr) return false;
    const models::UserRecord* u = users_by_id_.find(*uid);
    if (u == nullptr) return false;
    out_user = *u;
    return true;
}

bool TwitterEngine::search_user_exact_binary(const std::string& handle,
                                             models::UserRecord& out_user,
                                             dsa::SearchResult* metrics_out) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    const std::string target = normalize_handle(handle);
    const dsa::SearchResult res = dsa::binary_search(
        sorted_users_,
        target,
        [](const models::UserRecord& u, const std::string& key) -> int {
            if (u.handle < key) return -1;
            if (u.handle > key) return 1;
            return 0;
        },
        [](const models::UserRecord& a, const models::UserRecord& b) {
            return a.handle < b.handle;
        });

    if (metrics_out != nullptr) {
        *metrics_out = res;
    }

    // Build bounded sorted array snapshot and binary search trace steps
    std::string arr_json = "[";
    const size_t max_show = std::min<size_t>(sorted_users_.size(), 16);
    for (size_t i = 0; i < max_show; ++i) {
        if (i > 0) arr_json += ",";
        arr_json += "{\"index\":" + std::to_string(i) + ",\"handle\":\"" +
                    instrumentation::json_escape(sorted_users_[i].handle) + "\"}";
    }
    arr_json += "]";

    std::string steps_json = "[";
    if (sorted_users_.size() > 0) {
        size_t lo = 0;
        size_t hi = sorted_users_.size() - 1;
        bool first_step = true;
        while (lo <= hi) {
            const size_t mid = lo + (hi - lo) / 2;
            const std::string& mh = sorted_users_[mid].handle;
            const std::string action = (mh == target) ? "match" : (mh < target ? "go_right" : "go_left");
            if (!first_step) steps_json += ",";
            first_step = false;
            steps_json += "{\"low\":" + std::to_string(lo) + ",\"mid\":" + std::to_string(mid) +
                          ",\"high\":" + std::to_string(hi) + ",\"key\":\"" +
                          instrumentation::json_escape(mh) + "\",\"action\":\"" + action + "\"}";
            if (mh == target) break;
            if (mh < target) {
                lo = mid + 1;
            } else {
                if (mid == 0) break;
                hi = mid - 1;
            }
        }
    }
    steps_json += "]";

    const std::string state_json =
        "{\"type\":\"array\",\"items\":" + arr_json + ",\"total\":" +
        std::to_string(sorted_users_.size()) + ",\"truncated\":" +
        (sorted_users_.size() > max_show ? "true" : "false") + "}";

    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit II";
    ev.structure_name = "DynamicArray";
    ev.operation = "binary_search_user";
    ev.algorithm = "Binary Search";
    ev.nodes_visited = res.comparisons;
    ev.comparisons = res.comparisons;
    ev.structure_size = sorted_users_.size();
    ev.duration_ns = res.duration_ns;
    ev.time_complexity = "O(log n)";
    ev.space_complexity = "O(1)";
    ev.snapshot_after = res.found ? "found @" + target : "not found";
    ev.summary = "Binary Search on sorted_users_ for @" + target;
    ev.user_action = "Searched exact user @" + target;
    ev.sanitized_input = target;
    ev.steps_json = steps_json;
    ev.state_before_json = state_json;
    ev.state_after_json = state_json;
    ev.result_summary = res.found ? ("Found @" + target + " at index " + std::to_string(res.index))
                                  : ("@" + target + " not found");
    ev.plain_explanation = "Binary Search checks the middle of the sorted username list and cuts the remaining search space in half at each step.";
    ev.is_interactive = true;
    recorder_.record(std::move(ev));

    if (!res.found) return false;
    out_user = sorted_users_[res.index];
    return true;
}

std::vector<models::UserRecord> TwitterEngine::list_users_alphabetical_bst() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    std::vector<models::UserRecord> out;
    username_bst_.inorder([&](const std::string&, const int64_t& uid) {
        const models::UserRecord* u = users_by_id_.find(uid);
        if (u != nullptr) {
            out.push_back(*u);
        }
    });
    return out;
}

std::vector<std::string> TwitterEngine::suggest_usernames_bst(const std::string& prefix,
                                                              size_t limit) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    instrumentation::ScopedNanoTimer timer;
    const std::string norm = normalize_handle(prefix);
    std::vector<dsa::BinarySearchTree<std::string, int64_t>::BstTraceStep> trace_steps;
    size_t comparisons = 0;
    const auto matches = username_bst_.prefix_search_traced(norm, limit, trace_steps, comparisons);
    std::vector<std::string> handles;
    handles.reserve(matches.size());
    for (const auto& kv : matches) {
        handles.push_back(kv.first);
    }

    std::string steps_json = "[";
    for (size_t i = 0; i < trace_steps.size(); ++i) {
        if (i > 0) steps_json += ",";
        const auto& st = trace_steps[i];
        steps_json += "{\"key\":\"" + instrumentation::json_escape(st.key) +
                      "\",\"action\":\"" + instrumentation::json_escape(st.action) +
                      "\",\"decision\":\"" + instrumentation::json_escape(st.decision) +
                      "\",\"reason\":\"" + instrumentation::json_escape(st.reason) + "\"}";
    }
    steps_json += "]";

    const std::string tree_json = build_bst_snapshot_json(31);
    std::string result_list;
    for (size_t i = 0; i < handles.size(); ++i) {
        if (i > 0) result_list += ", ";
        result_list += "@" + handles[i];
    }
    if (result_list.empty()) result_list = "No matching usernames";

    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit VI";
    ev.structure_name = "BinarySearchTree";
    ev.operation = "prefix_suggest";
    ev.algorithm = "BST Range Inorder";
    ev.nodes_visited = trace_steps.size();
    ev.comparisons = comparisons;
    ev.tree_traversal_order = "Inorder";
    ev.structure_size = username_bst_.node_count();
    ev.duration_ns = timer.elapsed_ns();
    ev.time_complexity = "O(h + k)";
    ev.space_complexity = "O(h)";
    ev.snapshot_after = "matches=" + std::to_string(handles.size());
    ev.summary = "BST prefix suggestions for '" + norm + "' -> " + result_list;
    ev.user_action = "Searched for \"" + norm + "\"";
    ev.sanitized_input = norm;
    ev.steps_json = steps_json;
    ev.state_before_json = tree_json;
    ev.state_after_json = tree_json;
    ev.result_summary = result_list;
    ev.plain_explanation = "The Binary Search Tree stores usernames alphabetically. It compares '" +
                           norm + "' at each node and skips entire branches that cannot match.";
    ev.is_interactive = true;
    recorder_.record(std::move(ev));

    return handles;
}

std::vector<std::string> TwitterEngine::get_bst_inorder_handles() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    std::vector<std::string> out;
    username_bst_.inorder([&](const std::string& k, const int64_t&) { out.push_back(k); });
    return out;
}

std::vector<std::string> TwitterEngine::get_bst_preorder_handles() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    std::vector<std::string> out;
    username_bst_.preorder([&](const std::string& k, const int64_t&) { out.push_back(k); });
    return out;
}

std::vector<std::string> TwitterEngine::get_bst_postorder_handles() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    std::vector<std::string> out;
    username_bst_.postorder([&](const std::string& k, const int64_t&) { out.push_back(k); });
    return out;
}

size_t TwitterEngine::get_bst_height() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    return username_bst_.height();
}

void TwitterEngine::update_hashtag_counts(const std::vector<std::string>& tags,
                                          int delta,
                                          int64_t now_ms) {
    for (const std::string& tag : tags) {
        models::HashtagTrendRecord* rec = hashtag_stats_.find(tag);
        if (rec == nullptr) {
            if (delta > 0) {
                models::HashtagTrendRecord fresh;
                fresh.tag = tag;
                fresh.count = delta;
                fresh.last_updated_ms = now_ms;
                fresh.score = static_cast<double>(delta);
                hashtag_stats_.insert_or_assign(tag, fresh);
            }
        } else {
            rec->count += delta;
            if (rec->count <= 0) {
                hashtag_stats_.remove(tag);
            } else {
                rec->last_updated_ms = now_ms;
                rec->score = static_cast<double>(rec->count);
            }
        }
    }
}

bool TwitterEngine::create_tweet(int64_t author_id,
                                 const std::string& body,
                                 const std::string& media_label,
                                 int64_t timestamp_ms,
                                 models::TweetRecord& out_tweet,
                                 std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    instrumentation::ScopedNanoTimer timer;

    const models::UserRecord* author = users_by_id_.find(author_id);
    if (author == nullptr) {
        err_out = "Author user not found.";
        return false;
    }

    const std::string trimmed = trim_copy(body);
    if (trimmed.empty()) {
        err_out = "Tweet body cannot be empty.";
        return false;
    }
    if (trimmed.size() > 280) {
        err_out = "Tweet body exceeds 280 characters.";
        return false;
    }

    models::TweetRecord tweet;
    tweet.id = next_tweet_id_++;
    tweet.author_id = author->id;
    tweet.author_handle = author->handle;
    tweet.author_name = author->display_name;
    tweet.author_verified = author->verified;
    tweet.body = trimmed;
    tweet.media_label = trim_copy(media_label);
    tweet.created_at_ms = timestamp_ms;

    const std::string dll_before = build_dll_snapshot_json(8);
    const std::vector<std::string> tags = extract_hashtags(trimmed);
    const std::string pq_before = tags.empty() ? "" : build_trending_snapshot_json(timestamp_ms, 6);

    auto* node = timeline_dll_.insert_head(tweet);
    dsa::HashStats hstats;
    tweet_node_by_id_.insert_or_assign(tweet.id, node, &hstats);
    replies_by_tweet_.insert_or_assign(tweet.id, new dsa::SinglyLinkedList<models::ReplyRecord>());

    update_hashtag_counts(tags, 1, timestamp_ms);
    record_engagement_event(timestamp_ms);

    if (tweet_persistence_ != nullptr) {
        tweet_persistence_->save_tweet(tweet);
    }

    const std::string dll_after = build_dll_snapshot_json(8);
    std::string preview = trimmed.size() > 60 ? trimmed.substr(0, 57) + "..." : trimmed;
    const std::string steps_json =
        "[{\"step\":\"allocate_node\",\"detail\":\"Created a new timeline node for tweet #" +
        std::to_string(tweet.id) + "\"}," +
        "{\"step\":\"link_next\",\"detail\":\"Connected the new tweet to the previous top post\"}," +
        "{\"step\":\"update_head\",\"detail\":\"Set HEAD pointer to tweet #" +
        std::to_string(tweet.id) + " so it appears first on Home\"}]";

    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit IV";
    ev.structure_name = "DoublyLinkedList";
    ev.operation = "create_tweet";
    ev.algorithm = "insert_head";
    ev.nodes_visited = 1;
    ev.pointer_changes = 2;
    ev.structure_size = timeline_dll_.size();
    ev.duration_ns = timer.elapsed_ns();
    ev.time_complexity = "O(1)";
    ev.space_complexity = "O(1)";
    ev.snapshot_before = "size=" + std::to_string(timeline_dll_.size() - 1);
    ev.snapshot_after = "size=" + std::to_string(timeline_dll_.size());
    ev.summary = "Inserted tweet #" + std::to_string(tweet.id) + " at Doubly Linked List HEAD";
    ev.user_action = "@" + author->handle + " posted a tweet";
    ev.sanitized_input = "#" + std::to_string(tweet.id) + ": " + preview;
    ev.steps_json = steps_json;
    ev.state_before_json = dll_before;
    ev.state_after_json = dll_after;
    ev.result_summary = "Tweet #" + std::to_string(tweet.id) + " inserted at HEAD (list size " +
                        std::to_string(timeline_dll_.size()) + ")";
    ev.plain_explanation = "New posts always appear at the top of the timeline. A Doubly Linked List inserts at the head in O(1) constant time by updating two pointers.";
    ev.is_interactive = true;
    ev.actor_handle = author->handle;
    const uint64_t op_id = recorder_.record(std::move(ev));

    // Stage 2: Actual HashTableChaining tweet-ID indexing
    const auto bucket_info = tweet_node_by_id_.inspect_bucket(tweet.id);
    std::string chain_json = "[";
    for (size_t i = 0; i < bucket_info.chain_keys.size(); ++i) {
        if (i > 0) chain_json += ",";
        chain_json += "\"" + instrumentation::json_escape(bucket_info.chain_keys[i]) + "\"";
    }
    chain_json += "]";

    instrumentation::DsaEvent hash_ev;
    hash_ev.operation_id = op_id;
    hash_ev.syllabus_unit = "Unit II";
    hash_ev.structure_name = "HashTableChaining";
    hash_ev.operation = "create_tweet_hash";
    hash_ev.algorithm = "FNV-1a Hash + Separate Chaining";
    hash_ev.nodes_visited = bucket_info.chain_length;
    hash_ev.comparisons = hstats.probes;
    hash_ev.hash_collisions = hstats.collisions;
    hash_ev.structure_size = tweet_node_by_id_.size();
    hash_ev.duration_ns = timer.elapsed_ns();
    hash_ev.time_complexity = "O(1) average";
    hash_ev.space_complexity = "O(n)";
    hash_ev.summary = "Indexed tweet #" + std::to_string(tweet.id) + " in Hash Table bucket #" +
                      std::to_string(bucket_info.bucket_index);
    hash_ev.user_action = "@" + author->handle + " posted a tweet";
    hash_ev.sanitized_input = "tweet #" + std::to_string(tweet.id);
    hash_ev.steps_json =
        "[{\"step\":\"hash_id\",\"detail\":\"Computed hash(" + std::to_string(tweet.id) + ") % " +
        std::to_string(bucket_info.bucket_count) + " = bucket #" +
        std::to_string(bucket_info.bucket_index) + "\"}," +
        "{\"step\":\"store_ptr\",\"detail\":\"Stored pointer to the timeline node in bucket #" +
        std::to_string(bucket_info.bucket_index) + " for instant O(1) likes & deletes\"}]";
    hash_ev.state_after_json =
        "{\"type\":\"hash_bucket\",\"bucket_index\":" + std::to_string(bucket_info.bucket_index) +
        ",\"bucket_count\":" + std::to_string(bucket_info.bucket_count) +
        ",\"chain_length\":" + std::to_string(bucket_info.chain_length) +
        ",\"chain_keys\":" + chain_json + ",\"inserted_key\":\"" + std::to_string(tweet.id) + "\"}";
    hash_ev.result_summary = "Tweet #" + std::to_string(tweet.id) + " indexed in bucket #" +
                             std::to_string(bucket_info.bucket_index);
    hash_ev.plain_explanation = "Indexing the tweet ID in a Hash Table lets future likes, replies, and deletes find this post in O(1) time without scanning the timeline.";
    hash_ev.is_interactive = true;
    hash_ev.actor_handle = author->handle;
    recorder_.record(std::move(hash_ev));

    if (!tags.empty()) {
        const std::string pq_after = build_trending_snapshot_json(timestamp_ms, 6);
        instrumentation::DsaEvent pq_ev;
        pq_ev.operation_id = op_id;
        pq_ev.syllabus_unit = "Unit V";
        pq_ev.structure_name = "SortedPriorityQueue";
        pq_ev.operation = "trending_update";
        pq_ev.algorithm = "Sorted Priority Queue";
        pq_ev.nodes_visited = tags.size();
        pq_ev.structure_size = hashtag_stats_.size();
        pq_ev.duration_ns = timer.elapsed_ns();
        pq_ev.time_complexity = "O(n)";
        pq_ev.space_complexity = "O(n)";
        pq_ev.summary = "Updated Trending Priority Queue for #" + tags.front();
        pq_ev.user_action = "@" + author->handle + " updated Trending Hashtags";
        pq_ev.sanitized_input = "#" + tags.front();
        pq_ev.steps_json = "[{\"step\":\"score_update\",\"detail\":\"Incremented hashtag count and recalculated recency-weighted score for #" +
                           instrumentation::json_escape(tags.front()) + "\"},{\"step\":\"rerank\",\"detail\":\"Re-inserted into SortedPriorityQueue in descending score order\"}]";
        pq_ev.state_before_json = pq_before;
        pq_ev.state_after_json = pq_after;
        pq_ev.result_summary = "Trending queue updated for #" + tags.front();
        pq_ev.plain_explanation = "The Sorted Priority Queue keeps the hottest hashtags ranked by score so Trending always reads the top tags immediately.";
        pq_ev.is_interactive = true;
        pq_ev.actor_handle = author->handle;
        recorder_.record(std::move(pq_ev));
    }

    out_tweet = tweet;
    return true;
}

bool TwitterEngine::delete_tweet(int64_t requester_user_id,
                                 int64_t tweet_id,
                                 std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    instrumentation::ScopedNanoTimer timer;

    auto** node_ptr = tweet_node_by_id_.find(tweet_id);
    if (node_ptr == nullptr || *node_ptr == nullptr) {
        err_out = "Tweet not found.";
        return false;
    }

    auto* node = *node_ptr;
    if (node->data.author_id != requester_user_id) {
        err_out = "Unauthorized: cannot delete another user's tweet.";
        return false;
    }

    models::DeletedTweetUndoEntry undo_entry;
    undo_entry.tweet = node->data;
    undo_entry.hashtags = extract_hashtags(node->data.body);

    const std::string dll_before = build_dll_snapshot_json(8);
    auto** stack_ptr = undo_stacks_.find(requester_user_id);
    const size_t stack_before = (stack_ptr != nullptr && *stack_ptr != nullptr) ? (*stack_ptr)->size() : 0;
    if (stack_ptr != nullptr && *stack_ptr != nullptr) {
        (*stack_ptr)->push(undo_entry);
    }

    update_hashtag_counts(undo_entry.hashtags, -1, node->data.created_at_ms);
    tweet_node_by_id_.remove(tweet_id);
    timeline_dll_.remove_node(node);

    if (tweet_persistence_ != nullptr) {
        tweet_persistence_->mark_tweet_deleted(tweet_id);
    }

    const size_t stack_sz = (stack_ptr != nullptr && *stack_ptr != nullptr) ? (*stack_ptr)->size() : 0;
    const std::string dll_after = build_dll_snapshot_json(8);

    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit III & Unit IV";
    ev.structure_name = "LinkedStack + DoublyLinkedList";
    ev.operation = "delete_tweet";
    ev.algorithm = "push_undo + remove_node";
    ev.nodes_visited = 1;
    ev.pointer_changes = 2;
    ev.stack_size = stack_sz;
    ev.structure_size = timeline_dll_.size();
    ev.duration_ns = timer.elapsed_ns();
    ev.time_complexity = "O(1)";
    ev.space_complexity = "O(1)";
    ev.snapshot_after = "dll_size=" + std::to_string(timeline_dll_.size());
    ev.summary = "Deleted tweet #" + std::to_string(tweet_id) + " and pushed onto user undo stack";
    ev.user_action = "Deleted tweet #" + std::to_string(tweet_id);
    ev.sanitized_input = "tweet #" + std::to_string(tweet_id);
    ev.steps_json =
        "[{\"step\":\"hash_locate\",\"detail\":\"Located node #" + std::to_string(tweet_id) +
        " via HashTableChaining in O(1)\"}," +
        "{\"step\":\"push_stack\",\"detail\":\"Pushed tweet #" + std::to_string(tweet_id) +
        " onto Undo LinkedStack (size " + std::to_string(stack_before) + " -> " + std::to_string(stack_sz) + ")\"}," +
        "{\"step\":\"unlink_dll\",\"detail\":\"Re-linked prev.next and next.prev around deleted node\"}]";
    ev.state_before_json = dll_before;
    ev.state_after_json = "{\"type\":\"stack_and_dll\",\"stack_size\":" + std::to_string(stack_sz) +
                          ",\"top_tweet_id\":" + std::to_string(tweet_id) +
                          ",\"dll\":" + dll_after + "}";
    ev.result_summary = "Removed tweet #" + std::to_string(tweet_id) + " from timeline; Undo Stack size = " + std::to_string(stack_sz);
    ev.plain_explanation = "Deleting unlinks the post from the Doubly Linked List and pushes it onto your Undo Stack (Last-In, First-Out) so you can restore it immediately.";
    ev.is_interactive = true;
    recorder_.record(std::move(ev));

    return true;
}

bool TwitterEngine::undo_last_delete(int64_t requester_user_id,
                                     models::TweetRecord& restored_tweet,
                                     std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    instrumentation::ScopedNanoTimer timer;

    auto** stack_ptr = undo_stacks_.find(requester_user_id);
    if (stack_ptr == nullptr || *stack_ptr == nullptr || (*stack_ptr)->empty()) {
        err_out = "Nothing to undo for this user.";
        return false;
    }

    const std::string dll_before = build_dll_snapshot_json(8);
    const size_t stack_before = (*stack_ptr)->size();
    const models::DeletedTweetUndoEntry entry = (*stack_ptr)->pop();
    auto* node = timeline_dll_.insert_head(entry.tweet);
    tweet_node_by_id_.insert_or_assign(entry.tweet.id, node);
    update_hashtag_counts(entry.hashtags, 1, entry.tweet.created_at_ms);

    if (tweet_persistence_ != nullptr) {
        tweet_persistence_->save_tweet(entry.tweet);
    }

    const size_t stack_after = (*stack_ptr)->size();
    const std::string dll_after = build_dll_snapshot_json(8);

    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit III & Unit IV";
    ev.structure_name = "LinkedStack + DoublyLinkedList";
    ev.operation = "undo_last_delete";
    ev.algorithm = "pop_undo + insert_head";
    ev.nodes_visited = 1;
    ev.pointer_changes = 2;
    ev.stack_size = stack_after;
    ev.structure_size = timeline_dll_.size();
    ev.duration_ns = timer.elapsed_ns();
    ev.time_complexity = "O(1)";
    ev.space_complexity = "O(1)";
    ev.snapshot_after = "restored_id=" + std::to_string(entry.tweet.id);
    ev.summary = "Restored tweet #" + std::to_string(entry.tweet.id) + " from user undo stack";
    ev.user_action = "Restored deleted tweet #" + std::to_string(entry.tweet.id);
    ev.sanitized_input = "tweet #" + std::to_string(entry.tweet.id);
    ev.steps_json =
        "[{\"step\":\"pop_stack\",\"detail\":\"Popped tweet #" + std::to_string(entry.tweet.id) +
        " from Undo LinkedStack (size " + std::to_string(stack_before) + " -> " + std::to_string(stack_after) + ")\"}," +
        "{\"step\":\"relink_dll\",\"detail\":\"Re-inserted tweet #" + std::to_string(entry.tweet.id) +
        " into DoublyLinkedList and HashTableChaining\"}]";
    ev.state_before_json = dll_before;
    ev.state_after_json = "{\"type\":\"stack_and_dll\",\"stack_size\":" + std::to_string(stack_after) +
                          ",\"restored_tweet_id\":" + std::to_string(entry.tweet.id) +
                          ",\"dll\":" + dll_after + "}";
    ev.result_summary = "Restored tweet #" + std::to_string(entry.tweet.id) + " (Undo Stack size = " + std::to_string(stack_after) + ")";
    ev.plain_explanation = "Undo pops the most recently deleted post off the top of the Undo Stack and links it back into the timeline.";
    ev.is_interactive = true;
    recorder_.record(std::move(ev));

    restored_tweet = entry.tweet;
    return true;
}

bool TwitterEngine::get_tweet_by_id(int64_t tweet_id, models::TweetRecord& out_tweet) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    auto* const* node_ptr = tweet_node_by_id_.find(tweet_id);
    if (node_ptr == nullptr || *node_ptr == nullptr) return false;
    out_tweet = (*node_ptr)->data;
    return true;
}

std::vector<models::TweetRecord> TwitterEngine::get_chronological_timeline() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    instrumentation::ScopedNanoTimer timer;

    dsa::DynamicArray<models::TweetRecord> arr(timeline_dll_.size() > 0 ? timeline_dll_.size() : 4);
    timeline_dll_.traverse_forward([&](const models::TweetRecord& t) { arr.push_back(t); });

    const dsa::SortMetrics sm = dsa::merge_sort(arr, [](const models::TweetRecord& a,
                                                        const models::TweetRecord& b) {
        if (a.created_at_ms != b.created_at_ms) {
            return a.created_at_ms > b.created_at_ms;
        }
        return a.id > b.id;
    });

    std::vector<models::TweetRecord> out;
    out.reserve(arr.size());
    arr.traverse([&](const models::TweetRecord& t) { out.push_back(t); });

    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit II & Unit IV";
    ev.structure_name = "DoublyLinkedList + DynamicArray";
    ev.operation = "get_chronological_timeline";
    ev.algorithm = "Merge Sort";
    ev.nodes_visited = out.size();
    ev.comparisons = sm.comparisons;
    ev.structure_size = out.size();
    ev.duration_ns = timer.elapsed_ns();
    ev.time_complexity = "O(n log n)";
    ev.space_complexity = "O(n)";
    ev.snapshot_after = "count=" + std::to_string(out.size());
    ev.summary = "Chronological timeline sorted via Merge Sort";
    ev.user_action = "Loaded Following timeline";
    ev.result_summary = "Sorted " + std::to_string(out.size()) + " posts newest-first";
    ev.plain_explanation = "Merge Sort divides the timeline into halves and merges them in newest-first order in O(n log n) time.";
    ev.is_interactive = false;
    recorder_.record(std::move(ev));

    return out;
}

std::vector<models::TweetRecord> TwitterEngine::get_following_timeline(int64_t user_id) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    dsa::DynamicArray<models::TweetRecord> arr(16);

    timeline_dll_.traverse_forward([&](const models::TweetRecord& t) {
        if (t.author_id == user_id ||
            follow_edges_index_.contains(composite_pair_key(user_id, t.author_id))) {
            arr.push_back(t);
        }
    });

    dsa::merge_sort(arr, [](const models::TweetRecord& a, const models::TweetRecord& b) {
        if (a.created_at_ms != b.created_at_ms) {
            return a.created_at_ms > b.created_at_ms;
        }
        return a.id > b.id;
    });

    std::vector<models::TweetRecord> out;
    out.reserve(arr.size());
    arr.traverse([&](const models::TweetRecord& t) { out.push_back(t); });
    return out;
}

std::vector<models::RankedTweetRecord> TwitterEngine::get_for_you_timeline(
    int64_t now_ms,
    const EngagementWeights& weights) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    instrumentation::ScopedNanoTimer timer;

    dsa::SortedPriorityQueue<models::RankedTweetRecord, TweetScoreLowerPriority> pq;
    timeline_dll_.traverse_forward([&](const models::TweetRecord& t) {
        const double age_hours =
            std::max(0.0, static_cast<double>(now_ms - t.created_at_ms) / 3600000.0);
        const double recency_factor = 100.0 / (1.0 + age_hours);
        const double score = weights.recency_weight * recency_factor +
                             weights.like_weight * static_cast<double>(t.like_count) +
                             weights.repost_weight * static_cast<double>(t.repost_count) +
                             weights.reply_weight * static_cast<double>(t.reply_count);
        pq.enqueue({t, score});
    });

    const auto ranked = pq.to_descending_vector();
    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit V";
    ev.structure_name = "SortedPriorityQueue";
    ev.operation = "get_for_you_timeline";
    ev.algorithm = "Sorted-Array Priority Queue";
    ev.nodes_visited = ranked.size();
    ev.structure_size = ranked.size();
    ev.duration_ns = timer.elapsed_ns();
    ev.time_complexity = "O(n^2) total sorted inserts";
    ev.space_complexity = "O(n)";
    ev.snapshot_after = "ranked=" + std::to_string(ranked.size());
    ev.summary = "Ranked For You feed using educational engagement Priority Queue";
    ev.user_action = "Ranked For You timeline";
    ev.result_summary = "Ranked " + std::to_string(ranked.size()) + " posts by recency & engagement";
    ev.plain_explanation = "SortedPriorityQueue orders posts by a combined recency and engagement score so top posts appear first.";
    ev.is_interactive = false;
    recorder_.record(std::move(ev));
    return ranked;
}

std::vector<models::TweetRecord> TwitterEngine::get_top_engaged_tweets() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    dsa::DynamicArray<models::TweetRecord> arr(timeline_dll_.size() > 0 ? timeline_dll_.size() : 4);
    timeline_dll_.traverse_forward([&](const models::TweetRecord& t) { arr.push_back(t); });

    dsa::quick_sort(arr, [](const models::TweetRecord& a, const models::TweetRecord& b) {
        const int64_t eng_a = a.like_count + a.repost_count * 2 + a.reply_count;
        const int64_t eng_b = b.like_count + b.repost_count * 2 + b.reply_count;
        if (eng_a != eng_b) return eng_a > eng_b;
        return a.id > b.id;
    });

    std::vector<models::TweetRecord> out;
    out.reserve(arr.size());
    arr.traverse([&](const models::TweetRecord& t) { out.push_back(t); });
    return out;
}

std::vector<models::SortingComparisonRow> TwitterEngine::compare_sorting_algorithms() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    dsa::DynamicArray<models::TweetRecord> base(timeline_dll_.size() > 0 ? timeline_dll_.size() : 4);
    timeline_dll_.traverse_forward([&](const models::TweetRecord& t) { base.push_back(t); });

    auto cmp = [](const models::TweetRecord& a, const models::TweetRecord& b) {
        if (a.created_at_ms != b.created_at_ms) return a.created_at_ms > b.created_at_ms;
        return a.id > b.id;
    };

    dsa::DynamicArray<models::TweetRecord> c1 = base;
    dsa::DynamicArray<models::TweetRecord> c2 = base;
    dsa::DynamicArray<models::TweetRecord> c3 = base;
    dsa::DynamicArray<models::TweetRecord> c4 = base;
    dsa::DynamicArray<models::TweetRecord> c5 = base;

    const auto m1 = dsa::bubble_sort(c1, cmp);
    const auto m2 = dsa::selection_sort(c2, cmp);
    const auto m3 = dsa::insertion_sort(c3, cmp);
    const auto m4 = dsa::merge_sort(c4, cmp);
    const auto m5 = dsa::quick_sort(c5, cmp);

    return {
        {m1.algorithm, m1.element_count, m1.comparisons, m1.swaps, m1.moves, m1.duration_ns, "O(n)", "O(n^2)", "O(n^2)", "O(1)", true},
        {m2.algorithm, m2.element_count, m2.comparisons, m2.swaps, m2.moves, m2.duration_ns, "O(n^2)", "O(n^2)", "O(n^2)", "O(1)", false},
        {m3.algorithm, m3.element_count, m3.comparisons, m3.swaps, m3.moves, m3.duration_ns, "O(n)", "O(n^2)", "O(n^2)", "O(1)", true},
        {m4.algorithm, m4.element_count, m4.comparisons, m4.swaps, m4.moves, m4.duration_ns, "O(n log n)", "O(n log n)", "O(n log n)", "O(n)", true},
        {m5.algorithm, m5.element_count, m5.comparisons, m5.swaps, m5.moves, m5.duration_ns, "O(n log n)", "O(n log n)", "O(n^2)", "O(log n)", false},
    };
}

std::vector<models::TweetRecord> TwitterEngine::search_tweets_linear(
    const std::string& query,
    dsa::SearchResult* metrics_out) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    std::string needle = trim_copy(query);
    for (char& c : needle) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }

    dsa::DynamicArray<models::TweetRecord> all(timeline_dll_.size() > 0 ? timeline_dll_.size() : 4);
    timeline_dll_.traverse_forward([&](const models::TweetRecord& t) { all.push_back(t); });

    std::vector<models::TweetRecord> matches;
    dsa::SearchResult agg;
    std::string steps_json = "[";
    const size_t max_trace = 12;
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < all.size(); ++i) {
        ++agg.comparisons;
        std::string hay = all[i].body;
        for (char& c : hay) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        const bool matched = !needle.empty() && hay.find(needle) != std::string::npos;
        if (i < max_trace) {
            if (i > 0) steps_json += ",";
            std::string preview = all[i].body.size() > 38 ? all[i].body.substr(0, 35) + "..." : all[i].body;
            steps_json += "{\"index\":" + std::to_string(i) + ",\"id\":" + std::to_string(all[i].id) +
                          ",\"preview\":\"" + instrumentation::json_escape(preview) +
                          "\",\"matched\":" + (matched ? "true" : "false") + "}";
        }
        if (matched) {
            matches.push_back(all[i]);
            if (!agg.found) {
                agg.found = true;
                agg.index = i;
            }
        }
    }
    steps_json += "]";
    const auto t1 = std::chrono::steady_clock::now();
    agg.duration_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();

    if (metrics_out != nullptr) {
        *metrics_out = agg;
    }

    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit II";
    ev.structure_name = "DynamicArray";
    ev.operation = "linear_search_tweets";
    ev.algorithm = "Linear Search";
    ev.nodes_visited = all.size();
    ev.comparisons = agg.comparisons;
    ev.structure_size = all.size();
    ev.duration_ns = agg.duration_ns;
    ev.time_complexity = "O(n)";
    ev.space_complexity = "O(1)";
    ev.summary = "Linear Search scanned " + std::to_string(all.size()) + " tweets for '" + needle + "'";
    ev.user_action = "Searched posts for \"" + needle + "\"";
    ev.sanitized_input = needle;
    ev.steps_json = steps_json;
    ev.state_after_json = "{\"type\":\"linear_scan\",\"scanned\":" + std::to_string(all.size()) +
                          ",\"matches\":" + std::to_string(matches.size()) +
                          ",\"truncated\":" + (all.size() > max_trace ? "true" : "false") + "}";
    ev.result_summary = "Matched " + std::to_string(matches.size()) + " of " + std::to_string(all.size()) + " posts";
    ev.plain_explanation = "Linear Search checks each post in the timeline one by one because substring matching inside arbitrary text cannot use a sorted index.";
    ev.is_interactive = true;
    recorder_.record(std::move(ev));
    return matches;
}

void TwitterEngine::record_search_history(int64_t user_id, const std::string& query) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    const std::string cleaned = trim_copy(query);
    if (cleaned.empty()) return;
    auto** dq_ptr = search_history_by_user_.find(user_id);
    if (dq_ptr == nullptr || *dq_ptr == nullptr) return;
    auto* dq = *dq_ptr;
    dq->remove_first_if([&](const std::string& existing) { return existing == cleaned; });
    dq->push_front(cleaned);
    constexpr size_t kMaxSearchHistory = 10;
    while (dq->size() > kMaxSearchHistory) {
        dq->pop_back();
    }
}

std::vector<std::string> TwitterEngine::get_recent_searches(int64_t user_id) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    auto* const* dq_ptr = search_history_by_user_.find(user_id);
    if (dq_ptr == nullptr || *dq_ptr == nullptr) return {};
    return (*dq_ptr)->to_vector();
}

bool TwitterEngine::pop_oldest_search(int64_t user_id, std::string& out_query) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    auto** dq_ptr = search_history_by_user_.find(user_id);
    if (dq_ptr == nullptr || *dq_ptr == nullptr || (*dq_ptr)->empty()) return false;
    out_query = (*dq_ptr)->pop_back();
    return true;
}

void TwitterEngine::enqueue_notification(int64_t recipient_id,
                                         int64_t actor_id,
                                         const std::string& actor_handle,
                                         models::NotificationKind kind,
                                         int64_t target_tweet_id,
                                         const std::string& excerpt,
                                         int64_t now_ms,
                                         bool is_mention) {
    if (recipient_id == actor_id) return;
    models::NotificationRecord notif;
    notif.id = next_notification_id_++;
    notif.recipient_user_id = recipient_id;
    notif.actor_user_id = actor_id;
    notif.actor_handle = actor_handle;
    notif.kind = kind;
    notif.target_tweet_id = target_tweet_id;
    notif.excerpt = excerpt;
    notif.created_at_ms = now_ms;
    notif.is_mention = is_mention;
    pending_notifications_.enqueue(notif);
}

bool TwitterEngine::like_tweet(int64_t user_id, int64_t tweet_id, int64_t now_ms, std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    instrumentation::ScopedNanoTimer timer;
    const models::UserRecord* user = users_by_id_.find(user_id);
    if (user == nullptr) {
        err_out = "User not found.";
        return false;
    }
    auto** node_ptr = tweet_node_by_id_.find(tweet_id);
    if (node_ptr == nullptr || *node_ptr == nullptr) {
        err_out = "Tweet not found.";
        return false;
    }
    const std::string key = composite_pair_key(user_id, tweet_id);
    const auto bucket_before = likes_index_.inspect_bucket(key);
    if (!likes_index_.insert_unique(key, true)) {
        err_out = "Duplicate like prevented.";
        return false;
    }
    const auto bucket_after = likes_index_.inspect_bucket(key);
    (*node_ptr)->data.like_count += 1;
    record_engagement_event(now_ms);
    enqueue_notification((*node_ptr)->data.author_id, user_id, user->handle,
                         models::NotificationKind::Like, tweet_id, (*node_ptr)->data.body, now_ms, false);
    if (interaction_persistence_ != nullptr) {
        interaction_persistence_->save_like(user_id, tweet_id);
    }

    std::string chain_json = "[";
    for (size_t i = 0; i < bucket_after.chain_keys.size(); ++i) {
        if (i > 0) chain_json += ",";
        chain_json += "\"" + instrumentation::json_escape(bucket_after.chain_keys[i]) + "\"";
    }
    chain_json += "]";

    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit II";
    ev.structure_name = "HashTableChaining";
    ev.operation = "like_tweet";
    ev.algorithm = "FNV-1a Hash + Separate Chaining";
    ev.nodes_visited = bucket_after.chain_length;
    ev.comparisons = bucket_before.chain_length + 1;
    ev.hash_collisions = bucket_before.chain_length > 0 ? 1 : 0;
    ev.structure_size = likes_index_.size();
    ev.duration_ns = timer.elapsed_ns();
    ev.time_complexity = "O(1) average";
    ev.space_complexity = "O(n)";
    ev.summary = "Inserted like (" + key + ") into bucket #" + std::to_string(bucket_after.bucket_index);
    ev.user_action = "@" + user->handle + " liked tweet #" + std::to_string(tweet_id);
    ev.sanitized_input = "tweet #" + std::to_string(tweet_id) + " (key " + key + ")";
    ev.steps_json =
        "[{\"step\":\"hash_key\",\"detail\":\"Computed FNV-1a hash(key='" + key + "') % " +
        std::to_string(bucket_after.bucket_count) + " = bucket #" + std::to_string(bucket_after.bucket_index) + "\"}," +
        "{\"step\":\"duplicate_check\",\"detail\":\"Checked chain of length " +
        std::to_string(bucket_before.chain_length) + " -> not a duplicate\"}," +
        "{\"step\":\"insert_chain\",\"detail\":\"Inserted like record into bucket #" +
        std::to_string(bucket_after.bucket_index) + " (new like count = " +
        std::to_string((*node_ptr)->data.like_count) + ")\"}]";
    ev.state_before_json = "{\"type\":\"hash_bucket\",\"bucket_index\":" + std::to_string(bucket_before.bucket_index) +
                           ",\"bucket_count\":" + std::to_string(bucket_before.bucket_count) +
                           ",\"chain_length\":" + std::to_string(bucket_before.chain_length) + "}";
    ev.state_after_json = "{\"type\":\"hash_bucket\",\"bucket_index\":" + std::to_string(bucket_after.bucket_index) +
                          ",\"bucket_count\":" + std::to_string(bucket_after.bucket_count) +
                          ",\"chain_length\":" + std::to_string(bucket_after.chain_length) +
                          ",\"chain_keys\":" + chain_json + ",\"inserted_key\":\"" + key + "\"}";
    ev.result_summary = "Like stored in bucket #" + std::to_string(bucket_after.bucket_index) +
                        " (total likes on tweet #" + std::to_string(tweet_id) + ": " +
                        std::to_string((*node_ptr)->data.like_count) + ")";
    ev.plain_explanation = "A Hash Table turns the user+tweet pair into a bucket number in O(1) time, preventing duplicate likes instantly without scanning every like.";
    ev.is_interactive = true;
    ev.actor_handle = user->handle;
    recorder_.record(std::move(ev));
    return true;
}

bool TwitterEngine::unlike_tweet(int64_t user_id, int64_t tweet_id, std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    instrumentation::ScopedNanoTimer timer;
    const std::string key = composite_pair_key(user_id, tweet_id);
    const auto bucket_before = likes_index_.inspect_bucket(key);
    if (!likes_index_.remove(key)) {
        err_out = "Like record not found.";
        return false;
    }
    auto** node_ptr = tweet_node_by_id_.find(tweet_id);
    if (node_ptr != nullptr && *node_ptr != nullptr && (*node_ptr)->data.like_count > 0) {
        (*node_ptr)->data.like_count -= 1;
    }
    if (interaction_persistence_ != nullptr) {
        interaction_persistence_->remove_like(user_id, tweet_id);
    }
    const auto bucket_after = likes_index_.inspect_bucket(key);
    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit II";
    ev.structure_name = "HashTableChaining";
    ev.operation = "unlike_tweet";
    ev.algorithm = "FNV-1a Hash + Chain Remove";
    ev.nodes_visited = bucket_before.chain_length;
    ev.structure_size = likes_index_.size();
    ev.duration_ns = timer.elapsed_ns();
    ev.time_complexity = "O(1) average";
    ev.space_complexity = "O(n)";
    ev.summary = "Removed like (" + key + ") from bucket #" + std::to_string(bucket_before.bucket_index);
    ev.user_action = "Unliked tweet #" + std::to_string(tweet_id);
    ev.sanitized_input = "tweet #" + std::to_string(tweet_id);
    ev.steps_json = "[{\"step\":\"hash_remove\",\"detail\":\"Removed key '" + key + "' from bucket #" +
                    std::to_string(bucket_before.bucket_index) + "\"}]";
    ev.state_before_json = "{\"type\":\"hash_bucket\",\"bucket_index\":" + std::to_string(bucket_before.bucket_index) +
                           ",\"bucket_count\":" + std::to_string(bucket_before.bucket_count) +
                           ",\"chain_length\":" + std::to_string(bucket_before.chain_length) + "}";
    ev.state_after_json = "{\"type\":\"hash_bucket\",\"bucket_index\":" + std::to_string(bucket_after.bucket_index) +
                          ",\"bucket_count\":" + std::to_string(bucket_after.bucket_count) +
                          ",\"chain_length\":" + std::to_string(bucket_after.chain_length) + "}";
    ev.result_summary = "Removed like from bucket #" + std::to_string(bucket_before.bucket_index);
    ev.plain_explanation = "Unliking jumps directly to the same hash bucket and unlinks the user+tweet entry in O(1) average time.";
    ev.is_interactive = true;
    recorder_.record(std::move(ev));
    return true;
}

bool TwitterEngine::has_liked(int64_t user_id, int64_t tweet_id) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    return likes_index_.contains(composite_pair_key(user_id, tweet_id));
}

bool TwitterEngine::bookmark_tweet(int64_t user_id, int64_t tweet_id, std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    if (!users_by_id_.contains(user_id)) {
        err_out = "User not found.";
        return false;
    }
    if (!tweet_node_by_id_.contains(tweet_id)) {
        err_out = "Tweet not found.";
        return false;
    }
    if (!bookmarks_index_.insert_unique(composite_pair_key(user_id, tweet_id), true)) {
        err_out = "Duplicate bookmark prevented.";
        return false;
    }
    if (interaction_persistence_ != nullptr) {
        interaction_persistence_->save_bookmark(user_id, tweet_id);
    }
    return true;
}

bool TwitterEngine::unbookmark_tweet(int64_t user_id, int64_t tweet_id, std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    if (!bookmarks_index_.remove(composite_pair_key(user_id, tweet_id))) {
        err_out = "Bookmark not found.";
        return false;
    }
    if (interaction_persistence_ != nullptr) {
        interaction_persistence_->remove_bookmark(user_id, tweet_id);
    }
    return true;
}

bool TwitterEngine::has_bookmarked(int64_t user_id, int64_t tweet_id) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    return bookmarks_index_.contains(composite_pair_key(user_id, tweet_id));
}

bool TwitterEngine::add_reply(int64_t author_id,
                              int64_t parent_tweet_id,
                              int64_t parent_reply_id,
                              const std::string& body,
                              int64_t now_ms,
                              models::ReplyRecord& out_reply,
                              std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    const models::UserRecord* author = users_by_id_.find(author_id);
    if (author == nullptr) {
        err_out = "Author not found.";
        return false;
    }
    auto** node_ptr = tweet_node_by_id_.find(parent_tweet_id);
    if (node_ptr == nullptr || *node_ptr == nullptr) {
        err_out = "Parent tweet not found.";
        return false;
    }
    const std::string trimmed = trim_copy(body);
    if (trimmed.empty() || trimmed.size() > 280) {
        err_out = "Reply must be 1..280 characters.";
        return false;
    }

    models::ReplyRecord reply;
    reply.id = next_reply_id_++;
    reply.parent_tweet_id = parent_tweet_id;
    reply.parent_reply_id = parent_reply_id;
    reply.author_id = author_id;
    reply.author_handle = author->handle;
    reply.body = trimmed;
    reply.created_at_ms = now_ms;

    auto** list_ptr = replies_by_tweet_.find(parent_tweet_id);
    if (list_ptr != nullptr && *list_ptr != nullptr) {
        (*list_ptr)->push_back(reply);
    }
    (*node_ptr)->data.reply_count += 1;
    record_engagement_event(now_ms);
    enqueue_notification((*node_ptr)->data.author_id, author_id, author->handle,
                         models::NotificationKind::Reply, parent_tweet_id, trimmed, now_ms, true);

    out_reply = reply;
    return true;
}

std::vector<models::ReplyRecord> TwitterEngine::get_replies_for_tweet(int64_t tweet_id) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    std::vector<models::ReplyRecord> out;
    auto* const* list_ptr = replies_by_tweet_.find(tweet_id);
    if (list_ptr == nullptr || *list_ptr == nullptr) return out;
    (*list_ptr)->traverse([&](const models::ReplyRecord& r) { out.push_back(r); });
    return out;
}

bool TwitterEngine::follow_user(int64_t follower_id,
                                int64_t followee_id,
                                int64_t now_ms,
                                std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    if (follower_id == followee_id) {
        err_out = "Self-following is not allowed.";
        return false;
    }
    models::UserRecord* follower = users_by_id_.find(follower_id);
    models::UserRecord* followee = users_by_id_.find(followee_id);
    if (follower == nullptr || followee == nullptr) {
        err_out = "User not found.";
        return false;
    }
    const std::string key = composite_pair_key(follower_id, followee_id);
    if (!follow_edges_index_.insert_unique(key, true)) {
        err_out = "Duplicate follow relationship prevented.";
        return false;
    }

    auto** f_list = following_lists_.find(follower_id);
    if (f_list != nullptr && *f_list != nullptr) {
        (*f_list)->push_back(followee_id);
    }
    auto** r_list = follower_lists_.find(followee_id);
    if (r_list != nullptr && *r_list != nullptr) {
        (*r_list)->push_back(follower_id);
    }
    follower->following_count += 1;
    followee->followers_count += 1;

    enqueue_notification(followee_id, follower_id, follower->handle,
                         models::NotificationKind::Follow, 0, "", now_ms, false);
    if (interaction_persistence_ != nullptr) {
        interaction_persistence_->save_follow(follower_id, followee_id);
    }

    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit IV & Unit II";
    ev.structure_name = "SinglyLinkedList + HashTableChaining";
    ev.operation = "follow_user";
    ev.algorithm = "edge_hash_insert + list_push_back";
    ev.nodes_visited = 1;
    ev.pointer_changes = 2;
    ev.structure_size = follow_edges_index_.size();
    ev.time_complexity = "O(1)";
    ev.space_complexity = "O(1)";
    ev.summary = "@" + follower->handle + " followed @" + followee->handle;
    ev.user_action = "@" + follower->handle + " followed @" + followee->handle;
    ev.sanitized_input = "@" + followee->handle;
    ev.steps_json = "[{\"step\":\"hash_edge\",\"detail\":\"Inserted edge (" + key + ") in follow_edges_index_\"}," +
                    "{\"step\":\"push_following\",\"detail\":\"Appended @" + followee->handle + " to following SinglyLinkedList\"}," +
                    "{\"step\":\"push_follower\",\"detail\":\"Appended @" + follower->handle + " to follower SinglyLinkedList\"}]";
    ev.state_after_json = "{\"type\":\"follow_lists\",\"follower\":\"@" + follower->handle +
                          "\",\"followee\":\"@" + followee->handle +
                          "\",\"followee_followers\":" + std::to_string(followee->followers_count) + "}";
    ev.result_summary = "@" + followee->handle + " now has " + std::to_string(followee->followers_count) + " follower(s)";
    ev.plain_explanation = "A Hash Table prevents duplicate follows in O(1) time while Singly Linked Lists store each user's followers and following lists.";
    ev.is_interactive = true;
    ev.actor_handle = follower->handle;
    recorder_.record(std::move(ev));
    return true;
}

bool TwitterEngine::unfollow_user(int64_t follower_id,
                                  int64_t followee_id,
                                  std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    const std::string key = composite_pair_key(follower_id, followee_id);
    if (!follow_edges_index_.remove(key)) {
        err_out = "Follow relationship does not exist.";
        return false;
    }

    auto** f_list = following_lists_.find(follower_id);
    if (f_list != nullptr && *f_list != nullptr) {
        (*f_list)->remove_first_if([&](int64_t id) { return id == followee_id; });
    }
    auto** r_list = follower_lists_.find(followee_id);
    if (r_list != nullptr && *r_list != nullptr) {
        (*r_list)->remove_first_if([&](int64_t id) { return id == follower_id; });
    }
    models::UserRecord* follower = users_by_id_.find(follower_id);
    models::UserRecord* followee = users_by_id_.find(followee_id);
    if (follower != nullptr && follower->following_count > 0) {
        follower->following_count -= 1;
    }
    if (followee != nullptr && followee->followers_count > 0) {
        followee->followers_count -= 1;
    }
    if (interaction_persistence_ != nullptr) {
        interaction_persistence_->remove_follow(follower_id, followee_id);
    }

    const std::string f_handle = follower ? follower->handle : "user";
    const std::string t_handle = followee ? followee->handle : "user";
    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit IV & Unit II";
    ev.structure_name = "SinglyLinkedList + HashTableChaining";
    ev.operation = "unfollow_user";
    ev.algorithm = "edge_hash_remove + list_remove";
    ev.nodes_visited = 1;
    ev.pointer_changes = 2;
    ev.structure_size = follow_edges_index_.size();
    ev.time_complexity = "O(n)";
    ev.space_complexity = "O(1)";
    ev.summary = "@" + f_handle + " unfollowed @" + t_handle;
    ev.user_action = "@" + f_handle + " unfollowed @" + t_handle;
    ev.sanitized_input = "@" + t_handle;
    ev.steps_json = "[{\"step\":\"hash_remove\",\"detail\":\"Removed edge (" + key + ") from follow_edges_index_\"}," +
                    "{\"step\":\"unlink_lists\",\"detail\":\"Removed @" + t_handle + " and @" + f_handle + " from SinglyLinkedLists\"}]";
    ev.state_after_json = "{\"type\":\"follow_lists\",\"follower\":\"@" + f_handle +
                          "\",\"followee\":\"@" + t_handle +
                          "\",\"followee_followers\":" + std::to_string(followee ? followee->followers_count : 0) + "}";
    ev.result_summary = "@" + t_handle + " now has " + std::to_string(followee ? followee->followers_count : 0) + " follower(s)";
    ev.plain_explanation = "Unfollowing removes the relationship from the Hash Table and unlinks both users from their Singly Linked Lists.";
    ev.is_interactive = true;
    ev.actor_handle = f_handle;
    recorder_.record(std::move(ev));
    return true;
}

std::vector<models::UserRecord> TwitterEngine::get_followers(int64_t user_id) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    std::vector<models::UserRecord> out;
    auto* const* list_ptr = follower_lists_.find(user_id);
    if (list_ptr == nullptr || *list_ptr == nullptr) return out;
    (*list_ptr)->traverse([&](int64_t fid) {
        if (const models::UserRecord* u = users_by_id_.find(fid)) {
            out.push_back(*u);
        }
    });
    return out;
}

std::vector<models::UserRecord> TwitterEngine::get_following(int64_t user_id) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    std::vector<models::UserRecord> out;
    auto* const* list_ptr = following_lists_.find(user_id);
    if (list_ptr == nullptr || *list_ptr == nullptr) return out;
    (*list_ptr)->traverse([&](int64_t fid) {
        if (const models::UserRecord* u = users_by_id_.find(fid)) {
            out.push_back(*u);
        }
    });
    return out;
}

size_t TwitterEngine::count_mutual_connections(int64_t user_a, int64_t user_b) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    auto* const* list_a = following_lists_.find(user_a);
    if (list_a == nullptr || *list_a == nullptr) return 0;
    size_t mutual = 0;
    (*list_a)->traverse([&](int64_t candidate_id) {
        if (follow_edges_index_.contains(composite_pair_key(user_b, candidate_id))) {
            ++mutual;
        }
    });
    return mutual;
}

void TwitterEngine::refresh_recommendation_wheel(int64_t for_user_id) {
    recommendation_wheel_.clear();
    dsa::HashTableChaining<int64_t, bool> added;

    auto** my_following = following_lists_.find(for_user_id);
    if (my_following != nullptr && *my_following != nullptr) {
        (*my_following)->traverse([&](int64_t friend_id) {
            auto** friends_following = following_lists_.find(friend_id);
            if (friends_following != nullptr && *friends_following != nullptr) {
                (*friends_following)->traverse([&](int64_t candidate_id) {
                    if (candidate_id != for_user_id &&
                        !follow_edges_index_.contains(composite_pair_key(for_user_id, candidate_id)) &&
                        added.insert_unique(candidate_id, true)) {
                        recommendation_wheel_.insert(candidate_id);
                    }
                });
            }
        });
    }
}

std::vector<models::RecommendationItem> TwitterEngine::get_account_recommendations(
    int64_t user_id,
    size_t limit) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    refresh_recommendation_wheel(user_id);

    dsa::DynamicArray<models::RecommendationItem> items(8);
    auto* const* my_following = following_lists_.find(user_id);

    recommendation_wheel_.traverse_once([&](int64_t candidate_id) {
        const models::UserRecord* u = users_by_id_.find(candidate_id);
        if (u == nullptr) return;
        size_t mutual = 0;
        if (my_following != nullptr && *my_following != nullptr) {
            (*my_following)->traverse([&](int64_t friend_id) {
                if (follow_edges_index_.contains(composite_pair_key(friend_id, candidate_id))) {
                    ++mutual;
                }
            });
        }
        items.push_back({*u, mutual});
    });

    dsa::insertion_sort(items, [](const models::RecommendationItem& a,
                                  const models::RecommendationItem& b) {
        if (a.mutual_connections != b.mutual_connections) {
            return a.mutual_connections > b.mutual_connections;
        }
        return a.user.id < b.user.id;
    });

    std::vector<models::RecommendationItem> out;
    for (size_t i = 0; i < items.size() && out.size() < limit; ++i) {
        out.push_back(items[i]);
    }
    return out;
}

bool TwitterEngine::rotate_next_recommended_user(models::UserRecord& out_user) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    if (recommendation_wheel_.empty()) return false;
    const int64_t uid = recommendation_wheel_.rotate_next();
    const models::UserRecord* u = users_by_id_.find(uid);
    if (u == nullptr) return false;
    out_user = *u;
    return true;
}

std::vector<models::HashtagTrendRecord> TwitterEngine::get_trending_hashtags(
    int64_t now_ms,
    int64_t window_ms,
    size_t limit) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    dsa::SortedPriorityQueue<models::HashtagTrendRecord, HashtagLowerPriority> pq;

    hashtag_stats_.for_each([&](const std::string&, const models::HashtagTrendRecord& rec) {
        if (window_ms > 0 && (now_ms - rec.last_updated_ms) > window_ms) {
            return;  // expired outside trending window
        }
        models::HashtagTrendRecord scored = rec;
        const double age_hours =
            std::max(0.0, static_cast<double>(now_ms - rec.last_updated_ms) / 3600000.0);
        scored.score = static_cast<double>(rec.count) * (10.0 / (1.0 + age_hours));
        pq.enqueue(scored);
    });

    auto desc = pq.to_descending_vector();
    if (desc.size() > limit) {
        desc.resize(limit);
    }
    return desc;
}

bool TwitterEngine::process_next_notification(models::NotificationRecord& out_notification) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    if (pending_notifications_.empty()) return false;
    out_notification = pending_notifications_.dequeue();
    auto** list_ptr = user_notifications_.find(out_notification.recipient_user_id);
    if (list_ptr != nullptr && *list_ptr != nullptr) {
        (*list_ptr)->push_front(out_notification);
    }

    const models::UserRecord* rec_user = users_by_id_.find(out_notification.recipient_user_id);
    const std::string rec_handle = rec_user ? rec_user->handle : "user";
    std::string kind_str = "activity";
    switch (out_notification.kind) {
        case models::NotificationKind::Like: kind_str = "like"; break;
        case models::NotificationKind::Reply: kind_str = "reply"; break;
        case models::NotificationKind::Repost: kind_str = "repost"; break;
        case models::NotificationKind::Follow: kind_str = "follow"; break;
    }

    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit V & Unit IV";
    ev.structure_name = "LinearQueue + SinglyLinkedList";
    ev.operation = "deliver_notification";
    ev.algorithm = "LinearQueue dequeue + SinglyLinkedList push_front";
    ev.nodes_visited = 1;
    ev.queue_position = pending_notifications_.size();
    ev.pointer_changes = 1;
    ev.structure_size = pending_notifications_.size();
    ev.time_complexity = "O(1)";
    ev.space_complexity = "O(1)";
    ev.summary = "Delivered " + kind_str + " notification #" + std::to_string(out_notification.id) +
                 " to @" + rec_handle;
    ev.user_action = "Notification queued & delivered (" + kind_str + ")";
    ev.sanitized_input = "@" + out_notification.actor_handle + " -> @" + rec_handle + " (" + kind_str + ")";
    ev.steps_json = "[{\"step\":\"dequeue_fifo\",\"detail\":\"Dequeued " + kind_str + " notification #" +
                    std::to_string(out_notification.id) + " from pending LinearQueue\"}," +
                    "{\"step\":\"prepend_inbox\",\"detail\":\"Inserted at front of @" + rec_handle +
                    "'s notification SinglyLinkedList\"}]";
    ev.state_after_json = "{\"type\":\"queue_and_list\",\"notification_id\":" +
                          std::to_string(out_notification.id) + ",\"remaining_queue\":" +
                          std::to_string(pending_notifications_.size()) + "}";
    ev.result_summary = "Notification #" + std::to_string(out_notification.id) + " delivered to @" + rec_handle;
    ev.plain_explanation = "Notifications enter a First-In, First-Out Queue so alerts are delivered in the exact order they happened.";
    ev.is_interactive = true;
    ev.actor_handle = out_notification.actor_handle;
    recorder_.record(std::move(ev));
    return true;
}

size_t TwitterEngine::pending_notification_count() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    return pending_notifications_.size();
}

std::vector<models::NotificationRecord> TwitterEngine::get_user_notifications(int64_t user_id) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    std::vector<models::NotificationRecord> out;
    auto* const* list_ptr = user_notifications_.find(user_id);
    if (list_ptr == nullptr || *list_ptr == nullptr) return out;
    (*list_ptr)->traverse([&](const models::NotificationRecord& n) { out.push_back(n); });
    return out;
}

bool TwitterEngine::queue_message(int64_t sender_id,
                                  int64_t recipient_id,
                                  const std::string& body,
                                  int64_t now_ms,
                                  models::MessageRecord& out_msg,
                                  std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    if (!users_by_id_.contains(sender_id) || !users_by_id_.contains(recipient_id)) {
        err_out = "Sender or recipient not found.";
        return false;
    }
    const std::string trimmed = trim_copy(body);
    if (trimmed.empty()) {
        err_out = "Message cannot be empty.";
        return false;
    }

    models::MessageRecord msg;
    msg.id = next_message_id_++;
    msg.sender_id = sender_id;
    msg.recipient_id = recipient_id;
    msg.body = trimmed;
    msg.sent_at_ms = now_ms;
    msg.delivered = false;

    pending_messages_.enqueue(msg);
    out_msg = msg;

    instrumentation::DsaEvent ev;
    ev.syllabus_unit = "Unit V & Unit IV";
    ev.structure_name = "LinkedQueue + SinglyLinkedList";
    ev.operation = "send_direct_message";
    ev.algorithm = "LinkedQueue enqueue/dequeue + SinglyLinkedList push_back";
    ev.nodes_visited = 1;
    ev.queue_position = pending_messages_.size();
    ev.pointer_changes = 2;
    ev.structure_size = pending_messages_.size();
    ev.time_complexity = "O(1)";
    ev.space_complexity = "O(1)";
    ev.summary = "Queued DM #" + std::to_string(msg.id) + " (content redacted)";
    ev.user_action = "Sent a Direct Message";
    ev.sanitized_input = "message #" + std::to_string(msg.id) + " (private content hidden)";
    ev.steps_json = "[{\"step\":\"enqueue\",\"detail\":\"Enqueued sanitized DM #" + std::to_string(msg.id) +
                    " onto LinkedQueue (FIFO)\"},{\"step\":\"deliver_list\",\"detail\":\"Dequeued and appended to conversation SinglyLinkedList\"}]";
    ev.state_after_json = "{\"type\":\"queue_and_list\",\"message_id\":" + std::to_string(msg.id) +
                          ",\"queue_size\":" + std::to_string(pending_messages_.size()) + "}";
    ev.result_summary = "Message #" + std::to_string(msg.id) + " queued & delivered (content private)";
    ev.plain_explanation = "Direct Messages enter a FIFO Linked Queue for ordered delivery and are stored in a Singly Linked List history. Private text is never shown here.";
    ev.is_interactive = true;
    recorder_.record(std::move(ev));
    return true;
}

bool TwitterEngine::deliver_next_message(models::MessageRecord& out_delivered) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    if (pending_messages_.empty()) return false;
    models::MessageRecord msg = pending_messages_.dequeue();
    msg.delivered = true;

    const std::string ckey = conversation_key(msg.sender_id, msg.recipient_id);
    auto** hist = conversation_history_.find(ckey);
    if (hist == nullptr || *hist == nullptr) {
        auto* list = new dsa::SinglyLinkedList<models::MessageRecord>();
        list->push_back(msg);
        conversation_history_.insert_or_assign(ckey, list);
    } else {
        (*hist)->push_back(msg);
    }
    out_delivered = msg;
    return true;
}

size_t TwitterEngine::pending_message_count() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    return pending_messages_.size();
}

std::vector<models::MessageRecord> TwitterEngine::get_conversation_history(int64_t user_a,
                                                                           int64_t user_b) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    std::vector<models::MessageRecord> out;
    auto* const* hist = conversation_history_.find(conversation_key(user_a, user_b));
    if (hist == nullptr || *hist == nullptr) return out;
    (*hist)->traverse([&](const models::MessageRecord& m) { out.push_back(m); });
    return out;
}

uint64_t TwitterEngine::get_engagement_at(size_t day_of_week, size_t hour_of_day) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    return weekly_engagement_.get(day_of_week, hour_of_day);
}

uint64_t TwitterEngine::get_total_engagement() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    return weekly_engagement_.total_all();
}

std::vector<instrumentation::DsaEvent> TwitterEngine::get_recent_dsa_events() const {
    return recorder_.recent_events();
}

bool TwitterEngine::find_user_by_email(const std::string& email, models::UserRecord& out_user) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    std::string norm_email = trim_copy(email);
    for (char& c : norm_email) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    bool found = false;
    users_by_id_.for_each([&](const int64_t&, const models::UserRecord& u) {
        if (found) return;
        std::string u_email = u.email;
        for (char& c : u_email) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        if (u_email == norm_email) {
            out_user = u;
            found = true;
        }
    });
    return found;
}

bool TwitterEngine::update_user_profile(int64_t user_id,
                                        const std::string& display_name,
                                        const std::string& bio,
                                        models::UserRecord& out_user,
                                        std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    models::UserRecord* u = users_by_id_.find(user_id);
    if (u == nullptr) {
        err_out = "User not found.";
        return false;
    }
    const std::string trimmed_name = trim_copy(display_name);
    if (trimmed_name.empty() || trimmed_name.size() > 50) {
        err_out = "Display name must be 1..50 characters.";
        return false;
    }
    u->display_name = trimmed_name;
    u->bio = trim_copy(bio);
    rebuild_sorted_users_array();
    out_user = *u;
    return true;
}

bool TwitterEngine::repost_tweet(int64_t user_id,
                                 int64_t tweet_id,
                                 int64_t now_ms,
                                 std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    const models::UserRecord* user = users_by_id_.find(user_id);
    if (user == nullptr) {
        err_out = "User not found.";
        return false;
    }
    auto** node_ptr = tweet_node_by_id_.find(tweet_id);
    if (node_ptr == nullptr || *node_ptr == nullptr) {
        err_out = "Tweet not found.";
        return false;
    }
    const std::string key = composite_pair_key(user_id, tweet_id);
    if (!reposts_index_.insert_unique(key, true)) {
        err_out = "Duplicate repost prevented.";
        return false;
    }
    (*node_ptr)->data.repost_count += 1;
    record_engagement_event(now_ms);
    enqueue_notification((*node_ptr)->data.author_id, user_id, user->handle,
                         models::NotificationKind::Repost, tweet_id, (*node_ptr)->data.body, now_ms, false);
    return true;
}

bool TwitterEngine::unrepost_tweet(int64_t user_id, int64_t tweet_id, std::string& err_out) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    const std::string key = composite_pair_key(user_id, tweet_id);
    if (!reposts_index_.remove(key)) {
        err_out = "Repost record not found.";
        return false;
    }
    auto** node_ptr = tweet_node_by_id_.find(tweet_id);
    if (node_ptr != nullptr && *node_ptr != nullptr && (*node_ptr)->data.repost_count > 0) {
        (*node_ptr)->data.repost_count -= 1;
    }
    return true;
}

bool TwitterEngine::has_reposted(int64_t user_id, int64_t tweet_id) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    return reposts_index_.contains(composite_pair_key(user_id, tweet_id));
}

std::vector<models::TweetRecord> TwitterEngine::get_user_bookmarks(int64_t user_id) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    std::vector<models::TweetRecord> out;
    timeline_dll_.traverse_forward([&](const models::TweetRecord& t) {
        if (bookmarks_index_.contains(composite_pair_key(user_id, t.id))) {
            out.push_back(t);
        }
    });
    return out;
}

bool TwitterEngine::mark_notification_read(int64_t user_id, int64_t notification_id) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    auto* const* list_ptr = user_notifications_.find(user_id);
    if (list_ptr == nullptr || *list_ptr == nullptr) return false;
    models::NotificationRecord* found = (*list_ptr)->find_if(
        [&](const models::NotificationRecord& n) { return n.id == notification_id; });
    if (found == nullptr) return false;
    found->is_read = true;
    return true;
}

size_t TwitterEngine::mark_all_notifications_read(int64_t user_id) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    auto* const* list_ptr = user_notifications_.find(user_id);
    if (list_ptr == nullptr || *list_ptr == nullptr) return 0;
    size_t count = 0;
    auto* head = const_cast<dsa::SinglyLinkedList<models::NotificationRecord>::Node*>((*list_ptr)->head());
    while (head != nullptr) {
        if (!head->data.is_read) {
            head->data.is_read = true;
            ++count;
        }
        head = head->next;
    }
    return count;
}

size_t TwitterEngine::user_count() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    return users_by_id_.size();
}

size_t TwitterEngine::tweet_count() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    return timeline_dll_.size();
}

size_t TwitterEngine::undo_stack_size(int64_t user_id) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    auto* const* st = undo_stacks_.find(user_id);
    if (st == nullptr || *st == nullptr) return 0;
    return (*st)->size();
}

TwitterEngine::OverviewStats TwitterEngine::get_overview_stats() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    OverviewStats st;
    st.users = users_by_id_.size();
    st.tweets = timeline_dll_.size();
    st.bst_nodes = username_bst_.node_count();
    st.bst_height = username_bst_.height();
    st.sorted_users_capacity = sorted_users_.capacity();
    st.hash_users_load_factor = users_by_id_.load_factor();
    st.hash_tweets_load_factor = tweet_node_by_id_.load_factor();
    st.pending_notifications = pending_notifications_.size();
    st.pending_messages = pending_messages_.size();
    st.dsa_events_buffered = recorder_.size();
    st.total_engagement = weekly_engagement_.total_all();
    return st;
}

std::vector<std::string> TwitterEngine::get_timeline_node_links(size_t limit) const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    std::vector<std::string> out;
    auto* curr = timeline_dll_.head();
    size_t count = 0;
    while (curr != nullptr && count < limit) {
        std::ostringstream oss;
        oss << "tweet#" << curr->data.id << " (@" << curr->data.author_handle << ")@"
            << std::hex << reinterpret_cast<uintptr_t>(curr)
            << " -> next=" << reinterpret_cast<uintptr_t>(curr->next);
        out.push_back(oss.str());
        curr = curr->next;
        ++count;
    }
    return out;
}

void TwitterEngine::reconstruct_user(const models::UserRecord& user) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    users_by_id_.insert_or_assign(user.id, user);
    user_id_by_handle_.insert_or_assign(user.handle, user.id);
    user_id_by_handle_probe_.insert_or_assign(user.handle, user.id);
    username_bst_.insert(user.handle, user.id);

    following_lists_.insert_or_assign(user.id, new dsa::SinglyLinkedList<int64_t>());
    follower_lists_.insert_or_assign(user.id, new dsa::SinglyLinkedList<int64_t>());
    undo_stacks_.insert_or_assign(user.id, new dsa::LinkedStack<models::DeletedTweetUndoEntry>());
    user_notifications_.insert_or_assign(user.id, new dsa::SinglyLinkedList<models::NotificationRecord>());
    search_history_by_user_.insert_or_assign(user.id, new dsa::Deque<std::string>());

    if (user.id >= next_user_id_) {
        next_user_id_ = user.id + 1;
    }
}

void TwitterEngine::reconstruct_tweet(const models::TweetRecord& tweet) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    // Loaded newest-first from SQLite, so append at tail to preserve order.
    auto* node = timeline_dll_.insert_tail(tweet);
    tweet_node_by_id_.insert_or_assign(tweet.id, node);
    replies_by_tweet_.insert_or_assign(tweet.id, new dsa::SinglyLinkedList<models::ReplyRecord>());
    update_hashtag_counts(extract_hashtags(tweet.body), 1, tweet.created_at_ms);

    if (tweet.id >= next_tweet_id_) {
        next_tweet_id_ = tweet.id + 1;
    }
}

void TwitterEngine::reconstruct_like(int64_t user_id, int64_t tweet_id) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    likes_index_.insert_unique(composite_pair_key(user_id, tweet_id), true);
}

void TwitterEngine::reconstruct_repost(int64_t user_id, int64_t tweet_id) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    reposts_index_.insert_unique(composite_pair_key(user_id, tweet_id), true);
}

void TwitterEngine::reconstruct_bookmark(int64_t user_id, int64_t tweet_id) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    bookmarks_index_.insert_unique(composite_pair_key(user_id, tweet_id), true);
}

void TwitterEngine::reconstruct_follow(int64_t follower_id, int64_t followee_id) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    if (!follow_edges_index_.insert_unique(composite_pair_key(follower_id, followee_id), true)) {
        return;
    }
    if (auto** fl = following_lists_.find(follower_id); fl != nullptr && *fl != nullptr) {
        (*fl)->push_back(followee_id);
    }
    if (auto** rl = follower_lists_.find(followee_id); rl != nullptr && *rl != nullptr) {
        (*rl)->push_back(follower_id);
    }
}

void TwitterEngine::reconstruct_reply(const models::ReplyRecord& reply) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    if (auto** list_ptr = replies_by_tweet_.find(reply.parent_tweet_id);
        list_ptr != nullptr && *list_ptr != nullptr) {
        (*list_ptr)->push_back(reply);
    }
    if (reply.id >= next_reply_id_) {
        next_reply_id_ = reply.id + 1;
    }
}

void TwitterEngine::reconstruct_notification(const models::NotificationRecord& notif) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    if (auto** list_ptr = user_notifications_.find(notif.recipient_user_id);
        list_ptr != nullptr && *list_ptr != nullptr) {
        (*list_ptr)->push_front(notif);
    }
    if (notif.id >= next_notification_id_) {
        next_notification_id_ = notif.id + 1;
    }
}

void TwitterEngine::reconstruct_message(const models::MessageRecord& msg) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    const std::string ckey = conversation_key(msg.sender_id, msg.recipient_id);
    auto** hist = conversation_history_.find(ckey);
    if (hist == nullptr || *hist == nullptr) {
        auto* list = new dsa::SinglyLinkedList<models::MessageRecord>();
        list->push_back(msg);
        conversation_history_.insert_or_assign(ckey, list);
    } else {
        (*hist)->push_back(msg);
    }
    if (msg.id >= next_message_id_) {
        next_message_id_ = msg.id + 1;
    }
}

void TwitterEngine::reconstruct_engagement(int64_t timestamp_ms) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    record_engagement_event(timestamp_ms);
}

void TwitterEngine::finalize_reconstruction() {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    rebuild_sorted_users_array();
}

std::string TwitterEngine::build_dll_snapshot_json(size_t max_nodes) const {
    std::string nodes = "[";
    size_t count = 0;
    timeline_dll_.traverse_forward([&](const models::TweetRecord& t) {
        if (count >= max_nodes) return;
        if (count > 0) nodes += ",";
        std::string preview = t.body.size() > 42 ? t.body.substr(0, 39) + "..." : t.body;
        nodes += "{\"id\":" + std::to_string(t.id) +
                 ",\"author\":\"" + instrumentation::json_escape(t.author_handle) +
                 "\",\"preview\":\"" + instrumentation::json_escape(preview) + "\"}";
        ++count;
    });
    nodes += "]";
    return "{\"type\":\"dll\",\"nodes\":" + nodes + ",\"total\":" +
           std::to_string(timeline_dll_.size()) + ",\"truncated\":" +
           (timeline_dll_.size() > max_nodes ? "true" : "false") + "}";
}

std::string TwitterEngine::build_bst_snapshot_json(size_t max_nodes) const {
    const auto snaps = username_bst_.snapshot_nodes(max_nodes);
    std::string arr = "[";
    for (size_t i = 0; i < snaps.size(); ++i) {
        if (i > 0) arr += ",";
        const auto& n = snaps[i];
        arr += "{\"key\":\"" + instrumentation::json_escape(n.key) +
               "\",\"left\":\"" + instrumentation::json_escape(n.left_key) +
               "\",\"right\":\"" + instrumentation::json_escape(n.right_key) +
               "\",\"is_root\":" + (n.is_root ? "true" : "false") + "}";
    }
    arr += "]";
    return "{\"type\":\"bst\",\"nodes\":" + arr + ",\"total\":" +
           std::to_string(username_bst_.node_count()) + ",\"height\":" +
           std::to_string(username_bst_.height()) + ",\"truncated\":" +
           (username_bst_.node_count() > max_nodes ? "true" : "false") + "}";
}

std::string TwitterEngine::build_trending_snapshot_json(int64_t now_ms, size_t max_items) const {
    struct TrendLowerPriority {
        bool operator()(const models::HashtagTrendRecord& a,
                        const models::HashtagTrendRecord& b) const {
            if (a.score != b.score) return a.score < b.score;
            return a.tag > b.tag;
        }
    };
    dsa::SortedPriorityQueue<models::HashtagTrendRecord, TrendLowerPriority> pq;
    hashtag_stats_.for_each([&](const std::string&, const models::HashtagTrendRecord& rec) {
        if (rec.count == 0) return;
        const double age_hours =
            std::max(0.0, static_cast<double>(now_ms - rec.last_updated_ms) / 3600000.0);
        models::HashtagTrendRecord scored = rec;
        scored.score = static_cast<double>(rec.count) * (10.0 / (1.0 + age_hours));
        pq.enqueue(scored);
    });
    const auto ranked = pq.to_descending_vector();
    std::string arr = "[";
    const size_t limit = std::min(ranked.size(), max_items);
    for (size_t i = 0; i < limit; ++i) {
        if (i > 0) arr += ",";
        arr += "{\"rank\":" + std::to_string(i + 1) +
               ",\"tag\":\"" + instrumentation::json_escape(ranked[i].tag) +
               "\",\"count\":" + std::to_string(ranked[i].count) +
               ",\"score\":" + std::to_string(static_cast<int64_t>(ranked[i].score * 10.0) / 10.0) + "}";
    }
    arr += "]";
    return "{\"type\":\"priority_queue\",\"items\":" + arr + ",\"total\":" +
           std::to_string(ranked.size()) + "}";
}

}  // namespace xclone::services
