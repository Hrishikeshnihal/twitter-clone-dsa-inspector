# REST & WebSocket API Reference (`/api/v1`)

Base URL (local development): `http://127.0.0.1:8080`  
Authentication header for protected routes: `Authorization: Bearer <token>`  
Inspector header for `/api/v1/dsa/*`: `X-Inspector-Key: <configured_key>`

## Health
- `GET /health` → `200 OK`: `{"status":"ok","database_ready":true,"engine_ready":true,"users":N,"tweets":M}`

## Authentication
- `POST /api/v1/auth/register` — Body: `{"handle","display_name","email","password","bio?"}` → `201` `{"token","expires_at_ms","user"}` | `400`, `409`, `429`
- `POST /api/v1/auth/login` — Body: `{"email","password"}` → `200` `{"token","expires_at_ms","user"}` | `401` (generic invalid credentials), `429`
- `POST /api/v1/auth/logout` (Auth) → `200` `{"logged_out":true}`
- `GET /api/v1/auth/me` (Auth) → `200` `{"user":{...}}`

## Users & Profiles
- `GET /api/v1/users/{username}` → `200` `{"user":{...,"is_following":bool}}` | `404`
- `PATCH /api/v1/users/me` (Auth) — Body: `{"display_name","bio?"}` → `200` `{"user":{...}}`
- `GET /api/v1/users/{username}/posts` → `200` `{"tweets":[...]}`
- `GET /api/v1/users/{username}/followers` → `200` `{"users":[...]}`
- `GET /api/v1/users/{username}/following` → `200` `{"users":[...]}`

## Tweets & Interactions
- `POST /api/v1/tweets` (Auth) — Body: `{"body","media_label?"}` (1..280 chars) → `201` `{"tweet":{...}}`
- `GET /api/v1/tweets/{id}` → `200` `{"tweet":{...}}` | `404`
- `DELETE /api/v1/tweets/{id}` (Auth, owner only) → `200` `{"deleted":true,"tweet_id":id}` | `403`, `404`
- `POST /api/v1/tweets/undo-delete` (Auth) → `200` `{"tweet":{...}}` | `404`
- `POST|DELETE /api/v1/tweets/{id}/like` (Auth) → `200` `{"tweet":{...}}` | `409` on duplicate
- `POST|DELETE /api/v1/tweets/{id}/repost` (Auth) → `200` `{"tweet":{...}}` | `409` on duplicate
- `POST|DELETE /api/v1/tweets/{id}/bookmark` (Auth) → `200` `{"tweet":{...}}` | `409` on duplicate
- `POST|GET /api/v1/tweets/{id}/replies` (`POST` requires Auth) — Body: `{"body","parent_reply_id?"}` → `201`/`200`

## Timeline Feeds
- `GET /api/v1/feed/for-you?offset=0&limit=20` — Uses `SortedPriorityQueue` with `1.0*recency_decay + 2.0*likes + 3.0*reposts + 2.5*replies`.
- `GET /api/v1/feed/following?offset=0&limit=20` (Auth) — Uses `Merge Sort` chronological ordering.

## Search & Explore
- `GET /api/v1/search/users?q=<handle>` — Uses custom `Binary Search` on `sorted_users_`.
- `GET /api/v1/search/tweets?q=<text>` — Uses custom `Linear Search` and records user `Deque` search history.
- `GET /api/v1/search/suggestions?q=<prefix>` — Uses `BinarySearchTree` range prefix search.
- `GET /api/v1/trending` — Uses `SortedPriorityQueue` over `hashtag_stats_`.

## Followers & Recommendations
- `POST|DELETE /api/v1/users/{username}/follow` (Auth) — Prevents self-follow (`400`) & duplicates.
- `GET /api/v1/recommendations/users` (Auth) — Uses `SinglyLinkedList` mutuals + `CircularLinkedList`.

## Notifications, Bookmarks & Direct Messages
- `GET /api/v1/notifications` (Auth)
- `PATCH /api/v1/notifications/{id}/read` (Auth)
- `POST /api/v1/notifications/read-all` (Auth)
- `GET /api/v1/bookmarks` (Auth)
- `GET|POST /api/v1/conversations` (Auth) — `POST` body: `{"peer_handle"}`
- `GET|POST /api/v1/conversations/{id}/messages` (Auth, participant check `403`)

## Protected DSA Inspector (`/api/v1/dsa/*`, requires `X-Inspector-Key`)
- `GET /api/v1/dsa/overview`
- `GET /api/v1/dsa/events`
- `GET /api/v1/dsa/structures/{arrays|hashing|linked_lists|queues|trees|priority_queue}`
- `GET /api/v1/dsa/benchmarks`
- `POST /api/v1/dsa/compare/sorting`
- `POST /api/v1/dsa/compare/searching`
- `POST /api/v1/dsa/compare/hashing`

## WebSocket (`/ws/v1/stream`)
Connect and send first frame:
```json
{"type":"auth","token":"<bearer_token>","channels":["timeline","notifications","messages","dsa"],"inspector_key":"..."}
```
