const STORAGE_KEY = "xclone_api_base_url";

function normalizeBaseUrl(raw) {
  const trimmed = (raw || "").trim().replace(/\/+$/, "");
  if (!trimmed) return "";
  return trimmed;
}

function readInitialApiBaseUrl() {
  try {
    const params = new URLSearchParams(window.location.search);
    const fromQuery = normalizeBaseUrl(params.get("api"));
    if (fromQuery) {
      localStorage.setItem(STORAGE_KEY, fromQuery);
      return fromQuery;
    }
    const saved = normalizeBaseUrl(localStorage.getItem(STORAGE_KEY));
    if (saved) return saved;
  } catch {
    // Ignore storage/search errors.
  }
  return "";
}

export const CONFIG = {
  // Same-origin by default when served by Crow at http://127.0.0.1:8080;
  // configurable via ?api=... or localStorage when hosted on Cloudflare Pages.
  API_BASE_URL: readInitialApiBaseUrl(),
  REQUEST_TIMEOUT_MS: 10000,
  PAGE_SIZE: 20,
  MAX_TWEET_LENGTH: 280,

  isRemoteHosted() {
    const host = window.location.hostname;
    return (
      host !== "127.0.0.1" &&
      host !== "localhost" &&
      !host.startsWith("192.168.") &&
      !host.startsWith("10.") &&
      !host.startsWith("172.")
    );
  },

  setApiBaseUrl(url) {
    const clean = normalizeBaseUrl(url);
    this.API_BASE_URL = clean;
    try {
      if (clean) {
        localStorage.setItem(STORAGE_KEY, clean);
      } else {
        localStorage.removeItem(STORAGE_KEY);
      }
    } catch {
      // Ignore storage errors.
    }
    return clean;
  },

  getWsUrl(path) {
    if (this.API_BASE_URL) {
      const u = new URL(this.API_BASE_URL);
      const proto = u.protocol === "https:" ? "wss:" : "ws:";
      return `${proto}//${u.host}${path}`;
    }
    const proto = window.location.protocol === "https:" ? "wss:" : "ws:";
    return `${proto}//${window.location.host}${path}`;
  },
};
