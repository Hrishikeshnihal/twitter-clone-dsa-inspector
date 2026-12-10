# Zeal College Exhibition Setup Guide (Wireless & Internet-Independent)

This guide explains how to run the **Twitter/X Clone & Live C++ DSA Inspector** wirelessly at the exhibition without USB cables, ADB reverse, or an active internet connection.

---

## 1. One-Click Startup
1. Connect your laptop and demonstration phones to the **same trusted Wi-Fi network** (or a mobile hotspot created from your phone/laptop).
2. Double-click **`START_EXHIBITION.bat`** in `D:\Twitter-Clone`.
3. If multiple network interfaces exist, choose the Wi-Fi / Hotspot IPv4 interface.
4. When prompted for an **Inspector Access Key**, enter your private key (or press Enter to generate a random session key).
5. If Windows Firewall prompts to allow `xclone_server.exe` on Private networks, approve it (`y`).
6. The launcher verifies `/health` and automatically opens:
   - **Twitter/X Website**: `http://127.0.0.1:8080/`
   - **Live DSA Inspector (Projector)**: `http://127.0.0.1:8080/inspector.html`
   - **Exhibition QR Page**: `http://<LAPTOP_IP>:8080/exhibition.html`

---

## 2. Wireless Phone Connection (Android App)
1. On the Android app's **Welcome** screen (or **Settings → C++ Crow Backend URL**), tap the **Server Setup** icon.
2. Tap **Discover on Wi-Fi** — the app broadcasts a local UDP discovery probe (`45808`), verifies `/health`, and lists the laptop server. Tap **Connect**.
3. **QR / Manual Fallback**:
   - Paste the `xclone://connect?url=...` link from `/exhibition.html`, or type `http://<LAPTOP_IP>:8080` manually and tap **Test & Save Server**.
   - Changing the server IP never requires rebuilding or reinstalling the APK.

---

## 3. Visitor QR Code Access (Mobile Browser)
- Open `http://<LAPTOP_IP>:8080/exhibition.html` on the display/laptop.
- Visitors on the same Wi-Fi scan the **Website QR Code** with their camera, register a demonstration account, and post/like/search to trigger live C++ traces on the projector.
- **Note**: QR codes contain only the local server address—never passwords, tokens, or the Inspector Key.

---

## 4. Internet-Independent Operation
- All icons, fonts (system fallbacks), QR generation (`web/js/utils/qr.js`), SQLite persistence, and C++ DSA structures run **100% locally** on the LAN with zero external CDNs or cloud services.
- *(Note: "Internet-independent" means no internet is required, while phones still connect over local Wi-Fi to the laptop's C++ backend.)*

---

## 5. Firewall & Hotspot Troubleshooting
- If a phone cannot reach `http://<LAPTOP_IP>:8080/health`:
  - Confirm both laptop and phone are on the **same Wi-Fi / Hotspot** (and AP/Client isolation is off on the router).
  - Run `START_EXHIBITION.bat` as Administrator once to add the scoped Windows Firewall rule for `xclone_server.exe` (TCP `8080`, UDP `45808`, Private profile), or ensure your Windows Wi-Fi profile is set to **Private** (not Public).

---

## 6. Recommended Exhibition Demo Sequence
1. Open `/inspector.html` on the projector, sign in, enter your session Inspector Key, and click **Fullscreen**.
2. On the Android phone (wireless), open **Explore** and type `"a"` → `"al"` → watch **BinarySearchTree** highlight matches in green and skip pruned branches.
3. Post a tweet with `#ZealDSA` → watch **3 correlated stages** (`DoublyLinkedList` → `HashTableChaining` → `SortedPriorityQueue`).
4. Like the post → watch **HashTableChaining** bucket lookup.
5. Delete and Undo the post → watch **LinkedStack** push & pop.
6. Send a DM → watch **LinkedQueue** delivery with private message text hidden.

---

## 7. Shutdown
- Double-click **`STOP_EXHIBITION.bat`** (or run `powershell -File stop_exhibition.ps1 -RemoveFirewallRule` to also remove the temporary firewall rule). Existing SQLite data is preserved.

---

## 8. Security & Limitations
- Designed for a **trusted local exhibition network** only (uses cleartext HTTP/WS on LAN; production deployment requires HTTPS/WSS).
- Use **demonstration accounts only**—never enter real X credentials.
