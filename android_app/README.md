# X-Clone Flutter Mobile Client (`android_app/`)

Connected to the C++17 Crow + SQLite + Syllabus Data Structures backend (`backend/`).

## Dependencies Added
- `http: ^1.6.0` — Centralized REST client (`lib/core/networking/api_client.dart`)
- `web_socket_channel: ^3.0.3` — Authenticated real-time WebSocket stream (`lib/services/ws_service.dart`)
- `flutter_secure_storage: ^11.2.0` — Encrypted session token persistence (`lib/core/networking/token_storage.dart`)

## Architecture
- **Networking**: `ApiClient` handles `GET`, `POST`, `PATCH`, `DELETE`, Bearer token headers, 10s timeouts, 401 session expiration, and typed `ApiException` errors.
- **Repositories**: `ApiAuthRepository`, `ApiTimelineRepository`, `ApiExploreRepository`, `ApiNotificationRepository`, `ApiMessageRepository`, and `ApiProfileRepository` talk directly to `/api/v1/*`.
- **State**: `AppState` (`ChangeNotifier` + `AppStateScope`) coordinates optimistic UI updates with rollback on server rejection, pagination, WebSocket deduplication, and session-epoch isolation.

## Running with the C++ Backend
1. Start the C++ server:
   - USB (`adb reverse`):
     ```cmd
     d:\Twitter-Clone\backend\build\Release\xclone_server.exe --host 127.0.0.1 --port 8080 --db d:\Twitter-Clone\backend\data\xclone.db --seed
     adb reverse tcp:8080 tcp:8080
     ```
   - Wi-Fi (same trusted local network; find IP with `ipconfig`):
     ```cmd
     d:\Twitter-Clone\backend\build\Release\xclone_server.exe --host 0.0.0.0 --port 8080 --db d:\Twitter-Clone\backend\data\xclone.db --seed
     ```
2. Launch Flutter (supports Hot Reload):
   ```cmd
   cd d:\Twitter-Clone\android_app
   flutter run --dart-define=API_BASE_URL=http://127.0.0.1:8080
   ```
   (Use `http://10.0.2.2:8080` on Android Emulator or `http://<LAPTOP_IPV4>:8080` over Wi-Fi.)

## Known Limitations
- Media upload is not yet supported by the C++ backend; the Compose media button reports this clearly.
- User profile `Replies` and `Media` tabs await dedicated backend endpoints.
- Server-side `LinkedStack` undo history is per-server-session and does not survive a server restart.
