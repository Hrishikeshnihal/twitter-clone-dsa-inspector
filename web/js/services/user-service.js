import { ApiClient } from "../core/api-client.js";

export const UserService = {
  getProfile(username) {
    return ApiClient.get(`/api/v1/users/${encodeURIComponent(username)}`);
  },
  updateMe(displayName, bio) {
    return ApiClient.patch("/api/v1/users/me", {
      display_name: displayName,
      bio,
    });
  },
  getUserPosts(username) {
    return ApiClient.get(`/api/v1/users/${encodeURIComponent(username)}/posts`);
  },
  getFollowers(username) {
    return ApiClient.get(`/api/v1/users/${encodeURIComponent(username)}/followers`);
  },
  getFollowing(username) {
    return ApiClient.get(`/api/v1/users/${encodeURIComponent(username)}/following`);
  },
  toggleFollow(username, currentlyFollowing) {
    const path = `/api/v1/users/${encodeURIComponent(username)}/follow`;
    return currentlyFollowing ? ApiClient.delete(path) : ApiClient.post(path);
  },
  getRecommendations() {
    return ApiClient.get("/api/v1/recommendations/users");
  },
};
