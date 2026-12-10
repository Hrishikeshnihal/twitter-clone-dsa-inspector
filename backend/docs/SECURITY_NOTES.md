# Security Notes

- **Password Hashing:** All user passwords are hashed using **Argon2id** (`argon2id_hash_encoded`, `t=2`, `m=16384 KiB`, `p=1`, 16-byte CSPRNG salt). Plaintext passwords are never stored or logged.
- **Session Tokens:** Generated with Windows CNG `BCryptGenRandom` (256-bit / 32 bytes). Only the **SHA-256** digest (`token_hash`) is persisted in SQLite `sessions`.
- **SQL Injection Prevention:** Every SQLite query uses `sqlite3_prepare_v2` and `sqlite3_bind_*`; no user input is concatenated into SQL strings.
- **Authorization & Ownership:**
  - Acting `user_id` is always derived from the validated `Authorization: Bearer <token>` session, never from client-supplied JSON user IDs.
  - Tweet deletion (`DELETE /api/v1/tweets/{id}`), undo (`POST /api/v1/tweets/undo-delete`), bookmarks, notifications, and conversations enforce ownership/participant checks (`403 Forbidden` on mismatch).
  - DSA Inspector endpoints (`/api/v1/dsa/*`) require `X-Inspector-Key` and never return password hashes, session tokens, or private message bodies.
- **Rate Limiting & CORS:** Sliding-window per-IP rate limiting protects `/api/v1/auth/*` and `/api/v1/dsa/compare/*`. CORS is scoped to `ServerConfig::allowed_cors_origin`.
- **WebSocket Auth:** Tokens are sent in the first WebSocket JSON frame (`{"type":"auth","token":"..."}`), never in URL query strings.
