# Twitter/X Clone & Live C++ DSA Inspector

An educational, full-stack **Twitter/X clone** built for the **Data Structures Exhibition at Zeal College of Engineering and Research, Pune**.

Instead of relying on standard library containers (`std::map`, `std::sort`, `std::stack`, `std::queue`, `std::list`), all core application logic runs on **manually implemented C++17 Data Structures & Algorithms** backed by **SQLite WAL persistence**, a **Crow** REST + WebSocket server, a **Flutter Android app**, a **Vanilla HTML/CSS/JS desktop web app**, and a real-time **Live DSA Inspector** that visualizes every C++ operation as users interact with Twitter.

> **Educational Notice:** This is an independent educational project. Use demonstration accounts only — never enter real X/Twitter credentials.

---

## Architecture

```text
┌─────────────────────────────┐      ┌──────────────────────────────────┐
│  Android App (Flutter/Dart) │      │  Web SPA & Live Inspector (JS)   │
│  android_app/               │      │  web/                            │
│  - Online C++ API mode      │      │  - /               Twitter/X UI  │
│  - Offline Local Preview    │      │  - /inspector.html Live X-Ray    │
│  - LAN UDP / QR discovery   │      │  - /exhibition.html QR access    │
└──────────────┬──────────────┘      └────────────────┬─────────────────┘
               │   REST (/api/v1/*) + WebSocket       │
               │        (/ws/v1/stream)               │
               └──────────────────┬───────────────────┘
                                  ▼
               ┌──────────────────────────────────────┐
               │  C++17 Crow Backend (backend/)       │
               │  - Custom Syllabus DSA Engine        │
               │  - Transaction-Safe Instrumentation  │
               │  - Argon2id Auth + CNG Tokens        │
               │  - SQLite (WAL + Foreign Keys)       │
               └──────────────────────────────────────┘
```

---

## Manually Implemented C++ Data Structures (Syllabus Units I–VI)

Every data structure is genuinely integrated into live application features (no dummy exhibition code):

| Unit | Data Structure / Algorithm | Application Feature | Source |
| --- | --- | --- | --- |
| **Unit I** | `DynamicArray`, `EngagementMatrix` (2D array) | Recent searches, sorted user collections, 7×24 weekly engagement matrix | `backend/include/structures/arrays/` |
| **Unit II** | Linear Search & Binary Search | Tweet content search (`Linear`) & sorted user lookup (`Binary`) | `backend/include/algorithms/searching/` |
| **Unit II** | Bubble, Selection, Insertion, Merge, Quick Sort | Chronological timeline (`Merge`), engagement ranking (`Quick`), algorithm comparison | `backend/include/algorithms/sorting/` |
| **Unit II** | `HashTableChaining` & `HashTableLinearProbing` | User/Tweet ID indexing, duplicate prevention for likes, bookmarks, follows, hashtags | `backend/include/structures/hashing/` |
| **Unit III** | `ArrayStack` & `LinkedStack` | Per-user LIFO deleted-tweet undo stack | `backend/include/structures/stacks/` |
| **Unit IV** | `SinglyLinkedList`, `DoublyLinkedList`, `CircularLinkedList` | Main timeline (`Doubly`), replies & followers (`Singly`), rotating recommendations (`Circular`) | `backend/include/structures/linked_lists/` |
| **Unit V** | `LinearQueue`, `CircularQueue`, `SortedPriorityQueue`, `Deque`, `LinkedQueue` | Notifications (`LinearQueue`), trending hashtags (`SortedPriorityQueue`), DM delivery (`LinkedQueue`) | `backend/include/structures/queues/` |
| **Unit VI** | `BinarySearchTree` & `ArrayBinaryTree` | Live username prefix search & autocomplete (`O(h)` branch pruning) | `backend/include/structures/trees/` |

---

## Live C++ DSA Inspector (`/inspector.html`)

When a user searches, posts a tweet, likes, deletes/undoes, follows, or sends a direct message on either Android or Web, the C++ backend captures a **transaction-safe execution trace** (only emitted after SQLite commit) and streams it over `/ws/v1/stream`:

- **3-Section Projector UI:** *1. What the user just did* → *2. What happened inside C++* → *3. Why this data structure is useful*.
- **Multi-Stage Grouping:** Posting a tweet with a `#hashtag` plays correlated stages (`DoublyLinkedList` → `HashTableChaining` → `SortedPriorityQueue`) under one `operation_id`.
- **Technical Faculty Mode:** Expandable drawer showing syllabus unit, Big-O time/space complexity, real comparison/node/pointer counts, execution duration in microseconds, and the C++ source snippet.
- **Privacy:** Private DM text, passwords, emails, and session tokens are never broadcast to the inspector.

---

## Repository Structure

```text
Twitter-Clone/
├── android_app/            # Flutter Android client (OLED dark & light X UI, Online + Offline Mode)
├── backend/                # C++17 Crow server, SQLite persistence, custom DSA engine, CTest suite
├── web/                    # Vanilla HTML5/CSS3/ES-module Twitter SPA, DSA Inspector & Exhibition QR page
├── START_EXHIBITION.bat    # One-click Windows launcher (backend + firewall + browser tabs)
├── STOP_EXHIBITION.bat     # Clean shutdown script (preserves SQLite database)
├── start_exhibition.ps1    # PowerShell exhibition orchestrator
├── stop_exhibition.ps1     # PowerShell shutdown script
└── EXHIBITION_SETUP.md     # Detailed wireless & LAN exhibition guide
```

---

## Quick Start

### 1. Build the C++ Backend (Windows, MSVC + CMake)
```powershell
cmake -S backend -B backend/build
cmake --build backend/build --config Release
ctest --test-dir backend/build -C Release --output-on-failure
```

### 2. Run Locally / Exhibition Launcher
```powershell
$env:XCLONE_INSPECTOR_KEY = "your-private-inspector-key"
.\backend\build\Release\xclone_server.exe --host 0.0.0.0 --port 8080 --db backend/data/xclone_web_test.db --web-dir web --seed
```
Or double-click **`START_EXHIBITION.bat`** on Windows.
- **Twitter/X Website:** `http://127.0.0.1:8080/`
- **Live DSA Inspector:** `http://127.0.0.1:8080/inspector.html`
- **Exhibition QR Page:** `http://<LAPTOP_IP>:8080/exhibition.html`

### 3. Run or Build the Android App (Flutter)
```bash
cd android_app
flutter pub get
flutter analyze
flutter test
flutter build apk --debug
```
The Android app supports:
- **Wireless LAN Discovery** (UDP port `45808` + `/health` verification)
- **Manual / Tunnel URL** (works with `cloudflared` HTTPS/WSS tunnels over mobile data or any Wi-Fi)
- **Offline Mode (Local Preview)** from the Welcome screen when away from the C++ server.

### 4. Remote Access (Cloudflare Pages + Tunnel)
The `web/` frontend supports `?api=<BACKEND_URL>` so `index.html` and `inspector.html` can be hosted on Cloudflare Pages while talking to your local C++ server over a Cloudflare Quick Tunnel:
```powershell
cloudflared tunnel --protocol http2 --url http://127.0.0.1:8080
```
