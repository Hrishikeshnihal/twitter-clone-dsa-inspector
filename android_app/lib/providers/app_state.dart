import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';

import '../core/constants/api_endpoints.dart';
import '../core/networking/api_client.dart';
import '../core/networking/api_exception.dart';
import '../core/networking/token_storage.dart';
import '../models/message_model.dart';
import '../models/notification_model.dart';
import '../models/reply_node.dart';
import '../models/trend_model.dart';
import '../models/tweet_model.dart';
import '../models/user_model.dart';
import '../repositories/auth_repository.dart';
import '../repositories/explore_repository.dart';
import '../repositories/message_repository.dart';
import '../repositories/notification_repository.dart';
import '../repositories/offline_repositories.dart';
import '../repositories/profile_repository.dart';
import '../repositories/timeline_repository.dart';
import '../services/ws_service.dart';

class AppState extends ChangeNotifier {
  AppState({
    ApiClient? apiClient,
    TokenStorage? tokenStorage,
    AuthRepository? authRepository,
    TimelineRepository? timelineRepository,
    ExploreRepository? exploreRepository,
    NotificationRepository? notificationRepository,
    MessageRepository? messageRepository,
    ProfileRepository? profileRepository,
    this._enableWebSocket = true,
  }) {
    _tokenStorage = tokenStorage ?? SecureTokenStorage();
    _apiClient =
        apiClient ??
        ApiClient(
          baseUrl: ApiEndpoints.defaultBaseUrl,
          onUnauthorized: _handleUnauthorized,
        );
    _apiAuthRepo =
        authRepository ??
        ApiAuthRepository(client: _apiClient, tokenStorage: _tokenStorage);
    _apiTimelineRepo =
        timelineRepository ?? ApiTimelineRepository(client: _apiClient);
    _apiExploreRepo =
        exploreRepository ?? ApiExploreRepository(client: _apiClient);
    _apiNotificationRepo =
        notificationRepository ?? ApiNotificationRepository(client: _apiClient);
    _apiMessageRepo =
        messageRepository ?? ApiMessageRepository(client: _apiClient);
    _apiProfileRepo =
        profileRepository ?? ApiProfileRepository(client: _apiClient);
    _useApiRepositories();

    _wsService = WsService(
      onEvent: _handleWsEvent,
      onReconnected: () {
        if (isAuthenticated) {
          refreshTimeline();
          loadNotifications();
        }
      },
      onAuthFailed: _handleUnauthorized,
    );
  }

  late final TokenStorage _tokenStorage;
  late final ApiClient _apiClient;
  late final AuthRepository _apiAuthRepo;
  late final TimelineRepository _apiTimelineRepo;
  late final ExploreRepository _apiExploreRepo;
  late final NotificationRepository _apiNotificationRepo;
  late final MessageRepository _apiMessageRepo;
  late final ProfileRepository _apiProfileRepo;
  late AuthRepository _authRepo;
  late TimelineRepository _timelineRepo;
  late ExploreRepository _exploreRepo;
  late NotificationRepository _notificationRepo;
  late MessageRepository _messageRepo;
  late ProfileRepository _profileRepo;
  late final WsService _wsService;
  final bool _enableWebSocket;

  void _useApiRepositories() {
    _authRepo = _apiAuthRepo;
    _timelineRepo = _apiTimelineRepo;
    _exploreRepo = _apiExploreRepo;
    _notificationRepo = _apiNotificationRepo;
    _messageRepo = _apiMessageRepo;
    _profileRepo = _apiProfileRepo;
  }

  void _useOfflineRepositories() {
    final OfflineLocalStore store = OfflineLocalStore();
    _authRepo = OfflineAuthRepository(store);
    _timelineRepo = OfflineTimelineRepository(store);
    _exploreRepo = OfflineExploreRepository(store);
    _notificationRepo = OfflineNotificationRepository(store);
    _messageRepo = OfflineMessageRepository(store);
    _profileRepo = OfflineProfileRepository(store);
  }

  static const int _pageSize = 20;
  int _sessionEpoch = 0;

  ThemeMode _themeMode = ThemeMode.dark;
  ThemeMode get themeMode => _themeMode;

  String get serverBaseUrl => _apiClient.baseUrl;
  ValueListenable<WsConnectionStatus> get wsStatus => _wsService.status;

  UserModel? _currentUser;
  UserModel? get currentUser => _currentUser;
  bool get isAuthenticated => _currentUser != null;

  bool _offlineMode = false;
  bool get isOfflineMode => _offlineMode;

  bool _authLoading = false;
  bool get authLoading => _authLoading;
  String? _authError;
  String? get authError => _authError;

  bool _timelineLoading = false;
  bool get timelineLoading => _timelineLoading;
  bool _loadingMoreForYou = false;
  bool get loadingMoreForYou => _loadingMoreForYou;
  bool _loadingMoreFollowing = false;
  bool get loadingMoreFollowing => _loadingMoreFollowing;
  String? _timelineError;
  String? get timelineError => _timelineError;

  List<TweetModel> _forYouTweets = <TweetModel>[];
  List<TweetModel> get forYouTweets => _forYouTweets;
  int _forYouTotal = 0;
  bool get hasMoreForYou => _forYouTweets.length < _forYouTotal;

  List<TweetModel> _followingTweets = <TweetModel>[];
  List<TweetModel> get followingTweets => _followingTweets;
  int _followingTotal = 0;
  bool get hasMoreFollowing => _followingTweets.length < _followingTotal;

  List<TweetModel> _bookmarkedTweets = <TweetModel>[];
  List<TweetModel> get bookmarkedTweets => _bookmarkedTweets;

  List<TrendModel> _trends = <TrendModel>[];
  List<TrendModel> get trends => _trends;

  List<NotificationModel> _notifications = <NotificationModel>[];
  List<NotificationModel> get notifications => _notifications;
  int get unreadNotificationCount =>
      _notifications.where((NotificationModel n) => !n.isRead).length;

  List<ConversationModel> _conversations = <ConversationModel>[];
  List<ConversationModel> get conversations => _conversations;

  List<UserModel> _suggestedUsers = <UserModel>[];
  List<UserModel> get suggestedUsers => _suggestedUsers;

  bool _canUndoDelete = false;
  bool get canUndoDelete => _canUndoDelete;

  @override
  void dispose() {
    _wsService.dispose();
    _apiClient.dispose();
    super.dispose();
  }

  void toggleTheme() {
    _themeMode = _themeMode == ThemeMode.dark
        ? ThemeMode.light
        : ThemeMode.dark;
    notifyListeners();
  }

  Future<void> updateServerUrl(String url) async {
    final String prev = _apiClient.baseUrl;
    _apiClient.setBaseUrl(url);
    final String next = _apiClient.baseUrl;
    await _tokenStorage.writeServerUrl(next);

    // Never transfer an auth token from one server to a different server.
    if (prev != next || _offlineMode) {
      _offlineMode = false;
      _useApiRepositories();
      await _wsService.disconnect();
      _apiClient.setToken(null);
      await _tokenStorage.clearToken();
      _clearSessionState();
      notifyListeners();
      return;
    }

    notifyListeners();
    if (isAuthenticated) {
      await _connectWebSocketIfEnabled();
      await loadInitialData();
    }
  }

  Future<void> recoverConnection() async {
    if (!isAuthenticated) return;
    await _connectWebSocketIfEnabled();
    await refreshTimeline();
  }

  void clearAuthError() {
    if (_authError != null) {
      _authError = null;
      notifyListeners();
    }
  }

  Future<bool> restoreSession() async {
    final int epoch = _sessionEpoch;
    try {
      final String? savedServer = await _tokenStorage.readServerUrl();
      if (savedServer != null && savedServer.isNotEmpty) {
        _apiClient.setBaseUrl(savedServer);
      }
      final String? tokenServer = await _tokenStorage.readTokenServerUrl();
      if (tokenServer != null &&
          tokenServer.isNotEmpty &&
          tokenServer != _apiClient.baseUrl) {
        await _tokenStorage.clearToken();
        return false;
      }
      final AuthResult? res = await _authRepo.restoreSession();
      if (epoch != _sessionEpoch || res == null) {
        return false;
      }
      _currentUser = res.user;
      await _tokenStorage.writeServerUrl(_apiClient.baseUrl);
      await _tokenStorage.writeTokenServerUrl(_apiClient.baseUrl);
      await _connectWebSocketIfEnabled(token: res.token);
      await loadInitialData();
      notifyListeners();
      return true;
    } catch (_) {
      return false;
    }
  }

  Future<bool> signIn({required String email, required String password}) async {
    if (_authLoading) return false;
    _authLoading = true;
    _authError = null;
    notifyListeners();
    final int epoch = ++_sessionEpoch;
    try {
      final AuthResult res = await _authRepo.signIn(
        email: email,
        password: password,
      );
      if (epoch != _sessionEpoch) return false;
      _currentUser = res.user;
      await _tokenStorage.writeServerUrl(_apiClient.baseUrl);
      await _tokenStorage.writeTokenServerUrl(_apiClient.baseUrl);
      await _connectWebSocketIfEnabled(token: res.token);
      await loadInitialData();
      _authLoading = false;
      notifyListeners();
      return true;
    } on ApiException catch (e) {
      _authLoading = false;
      _authError = e.message;
      notifyListeners();
      return false;
    } catch (_) {
      _authLoading = false;
      _authError = 'Unable to sign in right now.';
      notifyListeners();
      return false;
    }
  }

  Future<bool> createAccount({
    required String displayName,
    required String handle,
    required String email,
    required String password,
  }) async {
    if (_authLoading) return false;
    _authLoading = true;
    _authError = null;
    notifyListeners();
    final int epoch = ++_sessionEpoch;
    try {
      final AuthResult res = await _authRepo.createAccount(
        displayName: displayName,
        handle: handle,
        email: email,
        password: password,
      );
      if (epoch != _sessionEpoch) return false;
      _currentUser = res.user;
      await _tokenStorage.writeServerUrl(_apiClient.baseUrl);
      await _tokenStorage.writeTokenServerUrl(_apiClient.baseUrl);
      await _connectWebSocketIfEnabled(token: res.token);
      await loadInitialData();
      _authLoading = false;
      notifyListeners();
      return true;
    } on ApiException catch (e) {
      _authLoading = false;
      _authError = e.message;
      notifyListeners();
      return false;
    } catch (_) {
      _authLoading = false;
      _authError = 'Unable to create account right now.';
      notifyListeners();
      return false;
    }
  }

  Future<void> enterOfflineMode() async {
    if (_authLoading) return;
    _authLoading = true;
    _authError = null;
    notifyListeners();
    final int epoch = ++_sessionEpoch;
    try {
      await _wsService.disconnect();
      _useOfflineRepositories();
      _offlineMode = true;
      final AuthResult res = await _authRepo.signIn(
        email: 'ada_lovelace',
        password: '',
      );
      if (epoch != _sessionEpoch) return;
      _currentUser = res.user;
      await loadInitialData();
    } catch (e) {
      _offlineMode = false;
      _useApiRepositories();
      _authError = 'Unable to start offline mode.';
    } finally {
      _authLoading = false;
      notifyListeners();
    }
  }

  Future<void> signOut() async {
    ++_sessionEpoch;
    await _wsService.disconnect();
    await _authRepo.signOut();
    _offlineMode = false;
    _useApiRepositories();
    _clearSessionState();
    notifyListeners();
  }

  void _handleUnauthorized() {
    if (_currentUser == null && _apiClient.bearerToken == null) return;
    ++_sessionEpoch;
    _wsService.disconnect();
    _apiClient.setToken(null);
    _tokenStorage.clearToken();
    _clearSessionState();
    _authError = 'Your session expired. Please sign in again.';
    notifyListeners();
  }

  void _clearSessionState() {
    _currentUser = null;
    _forYouTweets = <TweetModel>[];
    _followingTweets = <TweetModel>[];
    _bookmarkedTweets = <TweetModel>[];
    _notifications = <NotificationModel>[];
    _conversations = <ConversationModel>[];
    _suggestedUsers = <UserModel>[];
    _canUndoDelete = false;
    _timelineError = null;
  }

  Future<void> _connectWebSocketIfEnabled({String? token}) async {
    if (!_enableWebSocket) return;
    final String? tok = token ?? _apiClient.bearerToken;
    if (tok == null || tok.isEmpty) return;
    await _wsService.connect(baseUrl: _apiClient.baseUrl, token: tok);
  }

  Future<void> loadInitialData() async {
    await Future.wait(<Future<void>>[
      refreshTimeline(),
      loadTrends(),
      loadNotifications(),
      loadConversations(),
      loadBookmarks(),
      loadSuggestedUsers(),
    ]);
  }

  Future<void> refreshTimeline() async {
    final int epoch = _sessionEpoch;
    _timelineLoading = _forYouTweets.isEmpty;
    _timelineError = null;
    notifyListeners();
    try {
      final TimelinePage forYou = await _timelineRepo.fetchForYouTimeline(
        offset: 0,
        limit: _pageSize,
      );
      final TimelinePage following = await _timelineRepo.fetchFollowingTimeline(
        offset: 0,
        limit: _pageSize,
      );
      if (epoch != _sessionEpoch) return;
      _forYouTweets = forYou.tweets;
      _forYouTotal = forYou.total;
      _followingTweets = following.tweets;
      _followingTotal = following.total;
      _timelineLoading = false;
      notifyListeners();
    } on ApiException catch (e) {
      if (epoch != _sessionEpoch) return;
      _timelineLoading = false;
      _timelineError = e.message;
      notifyListeners();
    } catch (_) {
      if (epoch != _sessionEpoch) return;
      _timelineLoading = false;
      _timelineError = 'Failed to load timeline.';
      notifyListeners();
    }
  }

  Future<void> loadMoreForYou() async {
    if (_loadingMoreForYou || !hasMoreForYou) return;
    _loadingMoreForYou = true;
    notifyListeners();
    try {
      final TimelinePage page = await _timelineRepo.fetchForYouTimeline(
        offset: _forYouTweets.length,
        limit: _pageSize,
      );
      final Set<String> seen = _forYouTweets
          .map((TweetModel t) => t.id)
          .toSet();
      _forYouTweets = <TweetModel>[
        ..._forYouTweets,
        ...page.tweets.where((TweetModel t) => !seen.contains(t.id)),
      ];
      _forYouTotal = page.total;
    } finally {
      _loadingMoreForYou = false;
      notifyListeners();
    }
  }

  Future<void> loadMoreFollowing() async {
    if (_loadingMoreFollowing || !hasMoreFollowing) return;
    _loadingMoreFollowing = true;
    notifyListeners();
    try {
      final TimelinePage page = await _timelineRepo.fetchFollowingTimeline(
        offset: _followingTweets.length,
        limit: _pageSize,
      );
      final Set<String> seen = _followingTweets
          .map((TweetModel t) => t.id)
          .toSet();
      _followingTweets = <TweetModel>[
        ..._followingTweets,
        ...page.tweets.where((TweetModel t) => !seen.contains(t.id)),
      ];
      _followingTotal = page.total;
    } finally {
      _loadingMoreFollowing = false;
      notifyListeners();
    }
  }

  Future<TweetModel> createTweet({required String body}) async {
    final TweetModel created = await _timelineRepo.createTweet(body: body);
    _prependTweetIfMissing(created);
    return created;
  }

  Future<void> deleteTweet(String tweetId) async {
    await _timelineRepo.deleteTweet(tweetId);
    _forYouTweets = _forYouTweets
        .where((TweetModel t) => t.id != tweetId)
        .toList(growable: false);
    _followingTweets = _followingTweets
        .where((TweetModel t) => t.id != tweetId)
        .toList(growable: false);
    _bookmarkedTweets = _bookmarkedTweets
        .where((TweetModel t) => t.id != tweetId)
        .toList(growable: false);
    _canUndoDelete = true;
    notifyListeners();
  }

  Future<TweetModel> undoDeleteTweet() async {
    final TweetModel restored = await _timelineRepo.undoDeleteTweet();
    _canUndoDelete = false;
    _prependTweetIfMissing(restored);
    return restored;
  }

  Future<void> toggleLike(TweetModel tweet) async {
    final bool next = !tweet.isLiked;
    final TweetModel optimistic = tweet.copyWith(
      isLiked: next,
      likeCount: (tweet.likeCount + (next ? 1 : -1)).clamp(0, 1 << 30),
    );
    _updateTweetInLists(optimistic);
    try {
      final TweetModel authoritative = await _timelineRepo.toggleLike(tweet);
      _updateTweetInLists(authoritative);
    } catch (e) {
      _updateTweetInLists(tweet);
      rethrow;
    }
  }

  Future<void> toggleRepost(TweetModel tweet) async {
    final bool next = !tweet.isReposted;
    final TweetModel optimistic = tweet.copyWith(
      isReposted: next,
      repostCount: (tweet.repostCount + (next ? 1 : -1)).clamp(0, 1 << 30),
    );
    _updateTweetInLists(optimistic);
    try {
      final TweetModel authoritative = await _timelineRepo.toggleRepost(tweet);
      _updateTweetInLists(authoritative);
    } catch (e) {
      _updateTweetInLists(tweet);
      rethrow;
    }
  }

  Future<void> toggleBookmark(TweetModel tweet) async {
    final bool next = !tweet.isBookmarked;
    final TweetModel optimistic = tweet.copyWith(isBookmarked: next);
    _updateTweetInLists(optimistic);
    try {
      final TweetModel authoritative = await _timelineRepo.toggleBookmark(
        tweet,
      );
      _updateTweetInLists(authoritative);
      await loadBookmarks();
    } catch (e) {
      _updateTweetInLists(tweet);
      rethrow;
    }
  }

  Future<void> loadBookmarks() async {
    try {
      _bookmarkedTweets = await _timelineRepo.fetchBookmarks();
      notifyListeners();
    } catch (_) {}
  }

  Future<TweetModel> fetchTweetById(String tweetId) =>
      _timelineRepo.fetchTweetById(tweetId);

  Future<List<ReplyNode>> fetchReplies(String tweetId) =>
      _timelineRepo.fetchReplies(tweetId);

  Future<ReplyNode> addReply({
    required String parentTweetId,
    required String body,
  }) async {
    final ReplyNode node = await _timelineRepo.addReply(
      parentTweetId: parentTweetId,
      body: body,
    );
    final int idx = _forYouTweets.indexWhere(
      (TweetModel t) => t.id == parentTweetId,
    );
    if (idx != -1) {
      _updateTweetInLists(
        _forYouTweets[idx].copyWith(
          replyCount: _forYouTweets[idx].replyCount + 1,
        ),
      );
    }
    return node;
  }

  Future<void> loadTrends() async {
    try {
      _trends = await _exploreRepo.fetchTrends();
      notifyListeners();
    } catch (_) {}
  }

  Future<List<String>> autocomplete(String query) =>
      _exploreRepo.autocomplete(query);

  Future<List<TweetModel>> searchTweets(String query) =>
      _exploreRepo.searchTweets(query);

  Future<UserModel?> searchUserExact(String handle) =>
      _exploreRepo.searchUserExact(handle);

  Future<void> loadNotifications() async {
    try {
      _notifications = await _notificationRepo.fetchNotifications();
      notifyListeners();
    } catch (_) {}
  }

  Future<void> markNotificationRead(String notificationId) async {
    _notifications = _notifications
        .map(
          (NotificationModel n) =>
              n.id == notificationId ? n.copyWith(isRead: true) : n,
        )
        .toList(growable: false);
    notifyListeners();
    await _notificationRepo.markRead(notificationId);
  }

  Future<void> markAllNotificationsRead() async {
    _notifications = _notifications
        .map((NotificationModel n) => n.copyWith(isRead: true))
        .toList(growable: false);
    notifyListeners();
    await _notificationRepo.markAllRead();
  }

  Future<void> loadConversations() async {
    try {
      final Map<String, List<ChatMessageModel>> existingMessages =
          <String, List<ChatMessageModel>>{
            for (final ConversationModel c in _conversations)
              if (c.messages.isNotEmpty) c.id: c.messages,
          };
      final List<ConversationModel> fetched = await _messageRepo
          .fetchConversations();
      _conversations = fetched
          .map(
            (ConversationModel c) => existingMessages.containsKey(c.id)
                ? c.copyWith(messages: existingMessages[c.id])
                : c,
          )
          .toList(growable: false);
      notifyListeners();
    } catch (_) {}
  }

  Future<ConversationModel> createOrOpenConversation(String peerHandle) async {
    final ConversationModel conv = await _messageRepo.createOrOpenConversation(
      peerHandle,
    );
    if (!_conversations.any((ConversationModel c) => c.id == conv.id)) {
      _conversations = <ConversationModel>[conv, ..._conversations];
      notifyListeners();
    }
    await loadConversations();
    return conv;
  }

  Future<List<ChatMessageModel>> fetchMessages(String conversationId) async {
    final String uid = _currentUser?.id ?? '';
    final List<ChatMessageModel> msgs = await _messageRepo.fetchMessages(
      conversationId: conversationId,
      currentUserId: uid,
    );
    _conversations = _conversations
        .map(
          (ConversationModel c) =>
              c.id == conversationId ? c.copyWith(messages: msgs) : c,
        )
        .toList(growable: false);
    notifyListeners();
    return msgs;
  }

  Future<ChatMessageModel> sendMessage({
    required String conversationId,
    required String text,
  }) async {
    final String uid = _currentUser?.id ?? '';
    final ChatMessageModel sent = await _messageRepo.sendMessage(
      conversationId: conversationId,
      currentUserId: uid,
      text: text,
    );
    _appendMessageIfMissing(conversationId, sent);
    return sent;
  }

  Future<void> loadSuggestedUsers() async {
    try {
      _suggestedUsers = await _profileRepo.fetchSuggestedUsers();
      notifyListeners();
    } catch (_) {}
  }

  Future<UserModel> fetchUserProfile(String handle) =>
      _profileRepo.fetchUserByHandle(handle);

  Future<List<TweetModel>> fetchUserPosts(String handle) =>
      _profileRepo.fetchUserPosts(handle);

  Future<List<UserModel>> fetchFollowers(String handle) =>
      _profileRepo.fetchFollowers(handle);

  Future<List<UserModel>> fetchFollowing(String handle) =>
      _profileRepo.fetchFollowing(handle);

  Future<bool> toggleFollow(String handle, bool currentlyFollowing) async {
    final bool nowFollowing = await _profileRepo.toggleFollow(
      handle,
      currentlyFollowing,
    );
    if (_currentUser != null) {
      _currentUser = _currentUser!.copyWith(
        followingCount: (_currentUser!.followingCount + (nowFollowing ? 1 : -1))
            .clamp(0, 1 << 30),
      );
    }
    await refreshTimeline();
    await loadSuggestedUsers();
    notifyListeners();
    return nowFollowing;
  }

  Future<void> updateCurrentUserProfile({
    required String displayName,
    required String bio,
  }) async {
    final UserModel updated = await _profileRepo.updateCurrentUserProfile(
      displayName: displayName,
      bio: bio,
    );
    _currentUser = updated;
    notifyListeners();
  }

  void handleWsEventForTest(Map<String, dynamic> event) =>
      _handleWsEvent(event);

  void _handleWsEvent(Map<String, dynamic> payload) {
    final String? event = payload['event'] as String?;
    switch (event) {
      case 'tweet_created':
        if (payload['tweet'] is Map<String, dynamic>) {
          final TweetModel tweet = TweetModel.fromJson(
            payload['tweet'] as Map<String, dynamic>,
          );
          _prependTweetIfMissing(tweet);
          loadTrends();
        }
      case 'tweet_deleted':
        final String tid = (payload['tweet_id'] ?? '').toString();
        if (tid.isNotEmpty) {
          _forYouTweets = _forYouTweets
              .where((TweetModel t) => t.id != tid)
              .toList(growable: false);
          _followingTweets = _followingTweets
              .where((TweetModel t) => t.id != tid)
              .toList(growable: false);
          _bookmarkedTweets = _bookmarkedTweets
              .where((TweetModel t) => t.id != tid)
              .toList(growable: false);
          notifyListeners();
        }
      case 'like_changed':
        final String tid = (payload['tweet_id'] ?? '').toString();
        final int count = (payload['like_count'] as num?)?.toInt() ?? 0;
        final int idx = _forYouTweets.indexWhere((TweetModel t) => t.id == tid);
        if (idx != -1) {
          _updateTweetInLists(_forYouTweets[idx].copyWith(likeCount: count));
        }
      case 'reply_added':
        final String tid = (payload['tweet_id'] ?? '').toString();
        final int idx = _forYouTweets.indexWhere((TweetModel t) => t.id == tid);
        if (idx != -1) {
          _updateTweetInLists(
            _forYouTweets[idx].copyWith(
              replyCount: _forYouTweets[idx].replyCount + 1,
            ),
          );
        }
      case 'notification_created':
        loadNotifications();
      case 'message_created':
        final String convId = (payload['conversation_id'] ?? '').toString();
        final String uid = _currentUser?.id ?? '';
        if (convId.isNotEmpty) {
          if (!_conversations.any((ConversationModel c) => c.id == convId)) {
            loadConversations().then((_) => fetchMessages(convId));
            break;
          }
          final ChatMessageModel incoming = ChatMessageModel(
            id: 'ws_${payload['sent_at_ms'] ?? DateTime.now().millisecondsSinceEpoch}',
            senderId: (payload['sender_id'] ?? '').toString(),
            senderHandle: 'peer',
            text: payload['body'] as String? ?? '',
            sentAt: DateTime.fromMillisecondsSinceEpoch(
              (payload['sent_at_ms'] as num?)?.toInt() ??
                  DateTime.now().millisecondsSinceEpoch,
            ),
            isMe: (payload['sender_id'] ?? '').toString() == uid,
            delivered: true,
          );
          _appendMessageIfMissing(convId, incoming);
        }
    }
  }

  void _prependTweetIfMissing(TweetModel tweet) {
    if (_forYouTweets.any((TweetModel t) => t.id == tweet.id)) return;
    _forYouTweets = <TweetModel>[tweet, ..._forYouTweets];
    _forYouTotal += 1;
    if (tweet.authorHandle == _currentUser?.handle &&
        !_followingTweets.any((TweetModel t) => t.id == tweet.id)) {
      _followingTweets = <TweetModel>[tweet, ..._followingTweets];
      _followingTotal += 1;
    }
    notifyListeners();
  }

  void _appendMessageIfMissing(String convId, ChatMessageModel msg) {
    _conversations = _conversations
        .map((ConversationModel c) {
          if (c.id != convId) return c;
          final bool duplicate = c.messages.any(
            (ChatMessageModel m) =>
                m.id == msg.id ||
                (m.senderId == msg.senderId &&
                    m.text == msg.text &&
                    m.sentAt.millisecondsSinceEpoch ==
                        msg.sentAt.millisecondsSinceEpoch),
          );
          if (duplicate) return c;
          return c.copyWith(messages: <ChatMessageModel>[...c.messages, msg]);
        })
        .toList(growable: false);
    notifyListeners();
  }

  void _updateTweetInLists(TweetModel updated) {
    _forYouTweets = _forYouTweets
        .map((TweetModel t) => t.id == updated.id ? updated : t)
        .toList(growable: false);
    _followingTweets = _followingTweets
        .map((TweetModel t) => t.id == updated.id ? updated : t)
        .toList(growable: false);
    _bookmarkedTweets = _bookmarkedTweets
        .map((TweetModel t) => t.id == updated.id ? updated : t)
        .toList(growable: false);
    notifyListeners();
  }
}

class AppStateScope extends InheritedNotifier<AppState> {
  const AppStateScope({
    super.key,
    required AppState state,
    required super.child,
  }) : super(notifier: state);

  static AppState of(BuildContext context) {
    final AppStateScope? scope = context
        .dependOnInheritedWidgetOfExactType<AppStateScope>();
    assert(scope != null, 'AppStateScope not found in widget tree');
    return scope!.notifier!;
  }
}
