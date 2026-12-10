import { CONFIG } from "../config.js";
import { Storage } from "./storage.js";

export class WsClient {
  constructor({ onEvent, onStatusChange, onReconnected, onAuthFailed }) {
    this.onEvent = onEvent;
    this.onStatusChange = onStatusChange;
    this.onReconnected = onReconnected;
    this.onAuthFailed = onAuthFailed;
    this.ws = null;
    this.backoffMs = 1000;
    this.timer = null;
    this.intentionalClose = false;
    this.connectedOnce = false;
  }

  connect() {
    const token = Storage.getToken();
    if (!token) return;
    this.intentionalClose = false;
    this.backoffMs = 1000;
    this._open();
  }

  disconnect() {
    this.intentionalClose = true;
    this.connectedOnce = false;
    if (this.timer) {
      clearTimeout(this.timer);
      this.timer = null;
    }
    if (this.ws) {
      this.ws.close();
      this.ws = null;
    }
    this.onStatusChange?.("disconnected");
  }

  _open() {
    const token = Storage.getToken();
    if (this.intentionalClose || !token) return;

    const url = CONFIG.getWsUrl("/ws/v1/stream");
    this.onStatusChange?.("connecting");

    const ws = new WebSocket(url);
    this.ws = ws;

    ws.addEventListener("message", (evt) => {
      let msg;
      try {
        msg = JSON.parse(evt.data);
      } catch {
        return;
      }

      if (msg.event === "auth_required") {
        // First-frame JSON auth: token never placed in URL
        ws.send(
          JSON.stringify({
            type: "auth",
            token,
            channels: ["timeline", "notifications", "messages"],
          })
        );
        return;
      }

      if (msg.event === "authenticated") {
        const wasReconnect = this.connectedOnce;
        this.connectedOnce = true;
        this.backoffMs = 1000;
        this.onStatusChange?.("connected");
        if (wasReconnect) {
          this.onReconnected?.();
        }
        return;
      }

      if (msg.event === "auth_error") {
        this.intentionalClose = true;
        this.onStatusChange?.("disconnected");
        this.onAuthFailed?.();
        return;
      }

      this.onEvent?.(msg);
    });

    ws.addEventListener("close", () => {
      if (this.intentionalClose) return;
      this.onStatusChange?.("disconnected");
      const delay = this.backoffMs;
      this.backoffMs = Math.min(this.backoffMs * 2, 16000);
      this.timer = setTimeout(() => this._open(), delay);
    });
  }
}
