# X-Clone Backend — C++17 Data Structures, Crow & SQLite Server

**Institution:** Zeal College of Engineering and Research, Pune  
**Architecture:** Phase 2 C++17 Syllabus Data Structures Engine + Phase 3 Crow REST/WebSocket Server + SQLite WAL + Argon2id/BCrypt Security.

## Quick Start

```cmd
"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
cmake -S d:\Twitter-Clone\backend -B d:\Twitter-Clone\backend\build -A x64
cmake --build d:\Twitter-Clone\backend\build --config Release -j 4
ctest --test-dir d:\Twitter-Clone\backend\build -C Release --output-on-failure
d:\Twitter-Clone\backend\build\Release\xclone_server.exe --seed
```

## Key Features
- **Syllabus DSA Engine (`xclone_engine`)**: Hand-written DynamicArray, EngagementMatrix, Linear/Binary Search, 5 Sorting Algorithms, HashTableChaining & LinearProbing, Array/Linked Stacks, Singly/Doubly/Circular Linked Lists, Linear/Circular/SortedPriority/Linked Queues & Deque, Linked/Array Binary Search Trees.
- **Persistent SQLite Storage (`SqliteDb`)**: 17-table versioned schema with foreign keys, WAL mode, prepared statements, and startup reconstruction into all C++ data structures.
- **Security**: Argon2id password hashing (`phc-winner-argon2`), Windows CNG `BCryptGenRandom` 256-bit session tokens stored as SHA-256 hashes, per-IP rate limiting, and strict authorization checks.
- **Real-Time WebSockets (`/ws/v1/stream`)**: First-frame JSON token authentication with authorized public timeline, private notifications/DMs, and inspector-gated DSA event streams.

## Documentation Index
- [API_REFERENCE.md](API_REFERENCE.md) & [openapi.yaml](openapi.yaml)
- [DATABASE_SCHEMA.md](DATABASE_SCHEMA.md)
- [BACKEND_SETUP.md](BACKEND_SETUP.md)
- [SECURITY_NOTES.md](SECURITY_NOTES.md)
- [FLUTTER_INTEGRATION_GUIDE.md](FLUTTER_INTEGRATION_GUIDE.md)
- [SYLLABUS_COVERAGE.md](SYLLABUS_COVERAGE.md)
