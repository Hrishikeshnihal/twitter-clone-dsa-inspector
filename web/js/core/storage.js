const TOKEN_KEY = "xclone_session_token";
const THEME_KEY = "xclone_theme";

export const Storage = {
  // Session token kept in sessionStorage for refresh persistence in local educational deployment.
  getToken() {
    try {
      return sessionStorage.getItem(TOKEN_KEY) || "";
    } catch {
      return "";
    }
  },
  setToken(token) {
    try {
      if (token) {
        sessionStorage.setItem(TOKEN_KEY, token);
      } else {
        sessionStorage.removeItem(TOKEN_KEY);
      }
    } catch {
      // Ignore storage errors in restricted contexts
    }
  },
  clearToken() {
    this.setToken("");
  },
  getTheme() {
    try {
      const t = localStorage.getItem(THEME_KEY);
      return t === "light" ? "light" : "dark";
    } catch {
      return "dark";
    }
  },
  setTheme(theme) {
    try {
      localStorage.setItem(THEME_KEY, theme === "light" ? "light" : "dark");
    } catch {
      // Ignore
    }
  },
};
