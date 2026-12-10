# SQLite Database Schema (`SqliteDb`)

Engine: SQLite 3.46.1 (`PRAGMA foreign_keys = ON;`, `PRAGMA journal_mode = WAL;`).  
All queries use prepared statements (`sqlite3_prepare_v2` + `sqlite3_bind_*`) inside explicit `BEGIN IMMEDIATE` / `COMMIT` transactions.

## Tables (Schema Version 1)
1. `schema_migrations(version PK, description, applied_at_ms)`
2. `users(id PK, handle UNIQUE, display_name, email UNIQUE, bio, verified, followers_count, following_count, created_at_ms)`
3. `user_credentials(user_id PK FK->users, password_hash, updated_at_ms)`
4. `sessions(token_hash PK, user_id FK->users, created_at_ms, expires_at_ms, revoked)`
5. `tweets(id PK, author_id FK->users, body, created_at_ms, reply_count, repost_count, like_count, view_count, deleted)`
6. `tweet_media(id PK, tweet_id FK->tweets, media_label, media_type)`
7. `replies(id PK, parent_tweet_id FK->tweets, parent_reply_id, author_id FK->users, body, created_at_ms)`
8. `likes(user_id, tweet_id, created_at_ms, PK(user_id, tweet_id))`
9. `reposts(user_id, tweet_id, created_at_ms, PK(user_id, tweet_id))`
10. `bookmarks(user_id, tweet_id, created_at_ms, PK(user_id, tweet_id))`
11. `follows(follower_id, followee_id, created_at_ms, PK(follower_id, followee_id))`
12. `notifications(id PK, recipient_user_id FK->users, actor_user_id, actor_handle, kind, target_tweet_id, excerpt, created_at_ms, is_mention, is_read)`
13. `conversations(id PK, user_a_id FK->users, user_b_id FK->users, created_at_ms, UNIQUE(user_a_id, user_b_id))`
14. `messages(id PK, conversation_id FK->conversations, sender_id, recipient_id, body, sent_at_ms, delivered)`
15. `hashtag_activity(id PK, tweet_id FK->tweets, tag, created_at_ms)`
16. `undo_history(id PK, user_id FK->users, tweet_id, created_at_ms, undone)`
17. `engagement_events(id PK, user_id, event_type, timestamp_ms)`

## Coordinated Consistency Strategy
On server startup, `SqliteDb::load_into_engine` reconstructs all in-memory C++ data structures (`HashTableChaining`, `BinarySearchTree`, `DynamicArray`, `DoublyLinkedList`, `SinglyLinkedList`, `EngagementMatrix`, `SortedPriorityQueue`). During mutations (e.g., `POST /api/v1/tweets`), if the SQLite transaction fails, the in-memory `TwitterEngine` mutation is rolled back immediately so persistent storage and C++ structures never diverge.
