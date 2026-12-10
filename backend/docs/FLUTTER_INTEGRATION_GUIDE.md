# Flutter Integration Guide (For Phase 4)

The existing Flutter repositories in `android_app/lib/repositories/` were designed to match `/api/v1/*`:

| Flutter Repository | Backend Endpoints |
| :--- | :--- |
| `AuthRepository` | `POST /api/v1/auth/register`, `POST /api/v1/auth/login`, `POST /api/v1/auth/logout`, `GET /api/v1/auth/me` |
| `TimelineRepository` | `GET /api/v1/feed/for-you`, `GET /api/v1/feed/following`, `POST/DELETE /api/v1/tweets`, `POST/DELETE /api/v1/tweets/{id}/like`, `repost`, `bookmark`, `replies` |
| `ExploreRepository` | `GET /api/v1/trending`, `GET /api/v1/search/suggestions`, `GET /api/v1/search/tweets` |
| `NotificationRepository` | `GET /api/v1/notifications`, `PATCH /api/v1/notifications/{id}/read`, `POST /api/v1/notifications/read-all` |
| `MessageRepository` | `GET|POST /api/v1/conversations`, `GET|POST /api/v1/conversations/{id}/messages` |
| `ProfileRepository` | `GET /api/v1/users/{username}`, `PATCH /api/v1/users/me`, `POST|DELETE /api/v1/users/{username}/follow`, `GET /api/v1/recommendations/users` |

## WebSocket Connection
Connect to `ws://<host>:8080/ws/v1/stream` and immediately send:
```json
{"type":"auth","token":"<bearer_token>","channels":["timeline","notifications","messages"]}
```
