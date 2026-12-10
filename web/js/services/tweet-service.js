import { ApiClient } from "../core/api-client.js";
import { CONFIG } from "../config.js";

export const TweetService = {
  getForYou(offset = 0, limit = CONFIG.PAGE_SIZE) {
    return ApiClient.get(`/api/v1/feed/for-you?offset=${offset}&limit=${limit}`);
  },
  getFollowing(offset = 0, limit = CONFIG.PAGE_SIZE) {
    return ApiClient.get(`/api/v1/feed/following?offset=${offset}&limit=${limit}`);
  },
  create(body) {
    return ApiClient.post("/api/v1/tweets", { body });
  },
  getById(id) {
    return ApiClient.get(`/api/v1/tweets/${id}`);
  },
  remove(id) {
    return ApiClient.delete(`/api/v1/tweets/${id}`);
  },
  undoDelete() {
    return ApiClient.post("/api/v1/tweets/undo-delete");
  },
  toggleLike(tweet) {
    return tweet.is_liked
      ? ApiClient.delete(`/api/v1/tweets/${tweet.id}/like`)
      : ApiClient.post(`/api/v1/tweets/${tweet.id}/like`);
  },
  toggleRepost(tweet) {
    return tweet.is_reposted
      ? ApiClient.delete(`/api/v1/tweets/${tweet.id}/repost`)
      : ApiClient.post(`/api/v1/tweets/${tweet.id}/repost`);
  },
  toggleBookmark(tweet) {
    return tweet.is_bookmarked
      ? ApiClient.delete(`/api/v1/tweets/${tweet.id}/bookmark`)
      : ApiClient.post(`/api/v1/tweets/${tweet.id}/bookmark`);
  },
  getBookmarks() {
    return ApiClient.get("/api/v1/bookmarks");
  },
  getReplies(tweetId) {
    return ApiClient.get(`/api/v1/tweets/${tweetId}/replies`);
  },
  addReply(tweetId, body, parentReplyId = 0) {
    return ApiClient.post(`/api/v1/tweets/${tweetId}/replies`, {
      body,
      parent_reply_id: parentReplyId,
    });
  },
};
