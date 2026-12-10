import { ApiClient } from "../core/api-client.js";

export const MessageService = {
  listConversations() {
    return ApiClient.get("/api/v1/conversations");
  },
  createConversation(peerHandle) {
    return ApiClient.post("/api/v1/conversations", { peer_handle: peerHandle });
  },
  getMessages(conversationId) {
    return ApiClient.get(`/api/v1/conversations/${conversationId}/messages`);
  },
  sendMessage(conversationId, body) {
    return ApiClient.post(`/api/v1/conversations/${conversationId}/messages`, { body });
  },
};
