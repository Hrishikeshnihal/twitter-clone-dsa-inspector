# Backend Setup & Local Network Guide (Windows 11)

## Dependencies (Managed Automatically by CMake `FetchContent`)
- **Asio (Standalone)**: `asio-1-30-2`
- **Crow C++ Framework**: `v1.2.0`
- **SQLite3 Amalgamation**: `3.46.1`
- **Argon2 Reference (`phc-winner-argon2`)**: `20190702`
- **Windows CNG (`bcrypt.lib`)**: Built into Windows SDK for `BCryptGenRandom` and SHA-256.

## Build & Test Commands
```cmd
"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
cmake -S d:\Twitter-Clone\backend -B d:\Twitter-Clone\backend\build -A x64
cmake --build d:\Twitter-Clone\backend\build --config Release -j 4
ctest --test-dir d:\Twitter-Clone\backend\build -C Release --output-on-failure
```

## Configuration (CLI Flags & Environment Variables)
- `--host` / `XCLONE_BIND_ADDRESS` (default `127.0.0.1`)
- `--port` / `XCLONE_PORT` (default `8080`)
- `--db` / `XCLONE_DB_PATH` (default `data/xclone.db`)
- `--cors-origin` / `XCLONE_CORS_ORIGIN` (default `http://localhost:8080`)
- `--inspector-key` / `XCLONE_INSPECTOR_KEY` (disabled by default; set via environment variable or CLI flag for DSA inspector access)
- `--seed` (optional explicit synthetic exhibition seed data; never overwrites existing data)

## Testing on a Physical Android Phone (Trusted Local Network)
1. Find your Windows laptop's IPv4 address:
   ```cmd
   ipconfig
   ```
2. Start the server bound to `0.0.0.0` (or use `adb reverse tcp:8080 tcp:8080` over USB):
   ```cmd
   d:\Twitter-Clone\backend\build\Release\xclone_server.exe --host 0.0.0.0 --port 8080 --seed
   ```
3. Verify locally on the laptop:
   ```cmd
   curl.exe http://127.0.0.1:8080/health
   ```
4. If using Wi-Fi instead of `adb reverse`, add a narrowly scoped Windows Firewall rule for private networks only (do not disable Windows Firewall):
   ```powershell
   New-NetFirewallRule -DisplayName "XClone Dev 8080" -Direction Inbound -Protocol TCP -LocalPort 8080 -Action Allow -Profile Private
   ```
5. Test from the phone browser: `http://<LAPTOP_IPV4>:8080/health`.

> **Security Note:** Cleartext HTTP/WS is restricted to local development on a trusted network. Production deployment requires a TLS-terminating reverse proxy (HTTPS/WSS).
