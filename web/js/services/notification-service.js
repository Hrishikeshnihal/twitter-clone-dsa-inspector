import { ApiClient } from "../core/api-client.js";

export const NotificationService = {
  list() {
    return ApiClient.get("/api/v1/notifications");
  },
  markRead(id) {
    return ApiClient.patch(`/api/v1/notifications/${id}/read`);
  },
  markAllRead() {
    return ApiClient.post("/api/v1/notifications/read-all");
  },
};
