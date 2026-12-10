# X-Clone Desktop Website (`web/`)

HTML5 + CSS3 + Vanilla ES Modules Twitter/X desktop SPA connected to the C++17 Crow + SQLite + Syllabus Data Structures backend (`backend/`).

## Architecture
- **Entry**: `index.html`, `js/app.js`, `js/router.js` (hash routing `#/home`, `#/explore`, `#/notifications`, `#/messages`, `#/bookmarks`, `#/profile/<handle>`, `#/tweet/<id>`, `#/settings`), `js/state.js`.
- **Core**: `js/core/api-client.js` (Fetch API with 10s timeout, Bearer token, 401 handler), `js/core/websocket.js` (`/ws/v1/stream` with first-frame JSON auth and exponential backoff), `js/core/storage.js` (`sessionStorage` for session token refresh persistence; `localStorage` for theme only).
- **Services**: `auth-service.js`, `tweet-service.js`, `user-service.js`, `search-service.js`, `notification-service.js`, `message-service.js`.
- **Components & Pages**: Reusable DOM-safe (`textContent`, zero `innerHTML`) components and all Twitter/X desktop pages.
- **CSS3**: Modular `reset.css`, `variables.css`, `themes.css` (Pure Black `#000000` OLED dark + `#FFFFFF` light), `layout.css` (3-column desktop), `components.css`, `responsive.css`.

## Launch Commands
1. Start the C++ backend (serves `web/` on the same origin at `http://127.0.0.1:8080`):
   ```cmd
   d:\Twitter-Clone\backend\build\Release\xclone_server.exe --host 127.0.0.1 --port 8080 --db d:\Twitter-Clone\backend\data\xclone.db --web-dir d:\Twitter-Clone\web --seed
   ```
2. Open in browser:
   ```text
   http://127.0.0.1:8080
   ```

## Security & Limitations
- Session token is stored in `sessionStorage` to survive page refresh in this local educational deployment (cleared on logout/tab close; production requires `HttpOnly` cookies over HTTPS/WSS).
- Media upload and Profile `Replies`/`Media` tabs are marked unavailable until backend endpoints are added.
- Never embeds the DSA Inspector key or subscribes to privileged `/ws/v1/stream` `dsa` events.
