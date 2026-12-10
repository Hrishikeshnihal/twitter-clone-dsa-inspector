/// REST and WebSocket endpoints for the C++ Crow backend.
abstract final class ApiEndpoints {
  static const String defaultBaseUrl = String.fromEnvironment(
    'API_BASE_URL',
    defaultValue: 'http://127.0.0.1:8080',
  );

  // Health
  static const String health = '/health';

  // Auth
  static const String register = '/api/v1/auth/register';
  static const String login = '/api/v1/auth/login';
  static const String logout = '/api/v1/auth/logout';
  static const String me = '/api/v1/auth/me';

  // Users & Profiles
  static const String updateMe = '/api/v1/users/me';
  static String userProfile(String username) => '/api/v1/users/$username';
  static String userPosts(String username) => '/api/v1/users/$username/posts';
  static String userFollowers(String username) =>
      '/api/v1/users/$username/followers';
  static String userFollowing(String username) =>
      '/api/v1/users/$username/following';
  static String followUser(String username) => '/api/v1/users/$username/follow';
  static const String recommendationsUsers = '/api/v1/recommendations/users';

  // Tweets & Feeds
  static const String feedForYou = '/api/v1/feed/for-you';
  static const String feedFollowing = '/api/v1/feed/following';
  static const String tweets = '/api/v1/tweets';
  static const String undoDeleteTweet = '/api/v1/tweets/undo-delete';
  static String tweetById(String id) => '/api/v1/tweets/$id';
  static String tweetLike(String id) => '/api/v1/tweets/$id/like';
  static String tweetRepost(String id) => '/api/v1/tweets/$id/repost';
  static String tweetBookmark(String id) => '/api/v1/tweets/$id/bookmark';
  static String tweetReplies(String id) => '/api/v1/tweets/$id/replies';

  // Explore & Search
  static const String trending = '/api/v1/trending';
  static const String searchUsers = '/api/v1/search/users';
  static const String searchTweets = '/api/v1/search/tweets';
  static const String searchSuggestions = '/api/v1/search/suggestions';

  // Notifications & Bookmarks
  static const String notifications = '/api/v1/notifications';
  static String notificationRead(String id) => '/api/v1/notifications/$id/read';
  static const String notificationsReadAll = '/api/v1/notifications/read-all';
  static const String bookmarks = '/api/v1/bookmarks';

  // Direct Messages
  static const String conversations = '/api/v1/conversations';
  static String conversationMessages(String id) =>
      '/api/v1/conversations/$id/messages';

  // Authenticated WebSocket
  static const String wsStream = '/ws/v1/stream';
}
