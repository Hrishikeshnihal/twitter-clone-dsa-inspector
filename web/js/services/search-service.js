import { ApiClient } from "../core/api-client.js";

export const SearchService = {
  getTrending() {
    return ApiClient.get("/api/v1/trending");
  },
  getSuggestions(q) {
    return ApiClient.get(`/api/v1/search/suggestions?q=${encodeURIComponent(q)}`);
  },
  searchTweets(q) {
    return ApiClient.get(`/api/v1/search/tweets?q=${encodeURIComponent(q)}`);
  },
  searchUserExact(q) {
    return ApiClient.get(`/api/v1/search/users?q=${encodeURIComponent(q)}`);
  },
};
