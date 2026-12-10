import { ApiClient } from "../core/api-client.js";
import { Storage } from "../core/storage.js";

export const AuthService = {
  async register({ handle, displayName, email, password }) {
    const res = await ApiClient.post("/api/v1/auth/register", {
      handle,
      display_name: displayName,
      email,
      password,
    });
    Storage.setToken(res.token);
    return res.user;
  },

  async login({ email, password }) {
    const res = await ApiClient.post("/api/v1/auth/login", { email, password });
    Storage.setToken(res.token);
    return res.user;
  },

  async restoreSession() {
    if (!Storage.getToken()) return null;
    try {
      const res = await ApiClient.get("/api/v1/auth/me");
      return res.user || null;
    } catch {
      Storage.clearToken();
      return null;
    }
  },

  async logout() {
    try {
      if (Storage.getToken()) {
        await ApiClient.post("/api/v1/auth/logout");
      }
    } finally {
      Storage.clearToken();
    }
  },
};
