import { CONFIG } from "../config.js";
import { ApiError } from "./errors.js";
import { Storage } from "./storage.js";

let unauthorizedHandler = null;

export function setUnauthorizedHandler(fn) {
  unauthorizedHandler = fn;
}

async function request(method, path, body = null) {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), CONFIG.REQUEST_TIMEOUT_MS);

  const headers = { Accept: "application/json" };
  const token = Storage.getToken();
  if (token) {
    headers.Authorization = `Bearer ${token}`;
  }
  if (body !== null) {
    headers["Content-Type"] = "application/json";
  }

  let res;
  try {
    res = await fetch(`${CONFIG.API_BASE_URL}${path}`, {
      method,
      headers,
      body: body !== null ? JSON.stringify(body) : undefined,
      signal: controller.signal,
    });
  } catch (err) {
    clearTimeout(timer);
    if (err && err.name === "AbortError") {
      throw new ApiError("Request timed out. Check backend connection.", 0, true);
    }
    throw new ApiError("Cannot reach C++ backend server.", 0, true);
  }
  clearTimeout(timer);

  let data = {};
  const text = await res.text();
  if (text) {
    try {
      data = JSON.parse(text);
    } catch {
      throw new ApiError(`Invalid JSON response (HTTP ${res.status}).`, res.status);
    }
  }

  if (res.ok) {
    return data;
  }

  if (res.status === 401 && unauthorizedHandler) {
    unauthorizedHandler();
  }

  throw new ApiError(
    data.error || `Request failed with HTTP ${res.status}.`,
    res.status
  );
}

export const ApiClient = {
  get: (path) => request("GET", path),
  post: (path, body = null) => request("POST", path, body),
  patch: (path, body = null) => request("PATCH", path, body),
  delete: (path) => request("DELETE", path),
};
