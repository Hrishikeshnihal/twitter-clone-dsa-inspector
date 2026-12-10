import 'package:flutter/material.dart';

import '../core/networking/api_exception.dart';
import '../models/message_model.dart';
import '../models/notification_model.dart';
import '../models/reply_node.dart';
import '../models/trend_model.dart';
import '../models/tweet_model.dart';
import '../models/user_model.dart';
import 'auth_repository.dart';
import 'explore_repository.dart';
import 'message_repository.dart';
import 'notification_repository.dart';
import 'profile_repository.dart';
import 'timeline_repository.dart';

/// Explicit, local-only offline store used ONLY when the operator chooses
/// Offline Demo Mode away from the C++ backend. Never used silently when
/// connected to the real server.
class OfflineLocalStore {
  OfflineLocalStore() {
    _seed();
  }

  final List<UserModel> users = <UserModel>[];
  final List<TweetModel> tweets = <TweetModel>[];
  final Map<String, List<ReplyNode>> replies = <String, List<ReplyNode>>{};
  final List<NotificationModel> notifications = <NotificationModel>[];
  final List<ConversationModel> conversations = <ConversationModel>[];
  final List<TweetModel> _undoStack = <TweetModel>[];
  final Set<String> _followingHandles = <String>{'alan_turing'};

  UserModel? activeUser;
  int _nextTweetId = 100;
  int _nextReplyId = 200;
  int _nextMsgId = 300;

  void _seed() {
    final DateTime now = DateTime.now();
    final UserModel ada = UserModel(
      id: '1',
      displayName: 'Ada Lovelace',
      handle: 'ada_lovelace',
      bio: 'First programmer · Offline Local Preview',
      email: 'ada@zeal.edu',
      avatarColor: UserModel.colorForHandle('ada_lovelace'),
      bannerColor: const Color(0xFF15202B),
      verified: true,
      followersCount: 2,
      followingCount: 1,
    );
    final UserModel alan = UserModel(
      id: '2',
      displayName: 'Alan Turing',
      handle: 'alan_turing',
      bio: 'Computability & Priority Queue timeline ranking',
      email: 'alan@zeal.edu',
      avatarColor: UserModel.colorForHandle('alan_turing'),
      bannerColor: const Color(0xFF15202B),
      verified: true,
      followersCount: 1,
      followingCount: 1,
      isFollowing: true,
    );
    final UserModel grace = UserModel(
      id: '3',
      displayName: 'Grace Hopper',
      handle: 'grace_hopper',
      bio: 'Compilers & Doubly Linked List timelines',
      email: 'grace@zeal.edu',
      avatarColor: UserModel.colorForHandle('grace_hopper'),
      bannerColor: const Color(0xFF15202B),
      verified: true,
      followersCount: 1,
      followingCount: 0,
    );
    users.addAll(<UserModel>[ada, alan, grace]);
    activeUser = ada;

    tweets.addAll(<TweetModel>[
      TweetModel(
        id: '3',
        authorId: '3',
        authorName: 'Grace Hopper',
        authorHandle: 'grace_hopper',
        authorAvatarColor: grace.avatarColor,
        authorVerified: true,
        body:
            'DoublyLinkedList + HashTableChaining gives O(1) tweet delete & undo! #CPP',
        createdAt: now.subtract(const Duration(minutes: 25)),
        likeCount: 2,
        viewCount: 12,
      ),
      TweetModel(
        id: '2',
        authorId: '2',
        authorName: 'Alan Turing',
        authorHandle: 'alan_turing',
        authorAvatarColor: alan.avatarColor,
        authorVerified: true,
        body:
            'SortedPriorityQueue ranks For You posts using recency and engagement. #Algorithms',
        createdAt: now.subtract(const Duration(minutes: 40)),
        likeCount: 1,
        viewCount: 8,
      ),
      TweetModel(
        id: '1',
        authorId: '1',
        authorName: 'Ada Lovelace',
        authorHandle: 'ada_lovelace',
        authorAvatarColor: ada.avatarColor,
        authorVerified: true,
        body:
            'Welcome to our #CPP #DataStructures exhibition at Zeal College! (Offline Preview)',
        createdAt: now.subtract(const Duration(hours: 1)),
        likeCount: 3,
        viewCount: 21,
      ),
    ]);

    notifications.add(
      NotificationModel(
        id: '1',
        type: NotificationType.follow,
        actorName: 'Alan Turing',
        actorHandle: 'alan_turing',
        actorColor: alan.avatarColor,
        createdAt: now.subtract(const Duration(minutes: 15)),
        targetTweetId: null,
        tweetExcerpt: '',
        isRead: false,
      ),
    );

    conversations.add(
      ConversationModel(
        id: '1',
        peerName: alan.displayName,
        peerHandle: alan.handle,
        peerColor: alan.avatarColor,
        peerVerified: alan.verified,
        messages: <ChatMessageModel>[
          ChatMessageModel(
            id: '1',
            senderId: alan.id,
            senderHandle: alan.handle,
            text: 'Welcome! This is an offline local preview thread.',
            sentAt: now.subtract(const Duration(minutes: 10)),
            isMe: false,
          ),
        ],
      ),
    );
  }
}

class OfflineAuthRepository implements AuthRepository {
  OfflineAuthRepository(this.store);

  final OfflineLocalStore store;

  @override
  Future<AuthResult> signIn({
    required String email,
    required String password,
  }) async {
    final String norm = email.trim().toLowerCase();
    final UserModel user = store.users.firstWhere(
      (UserModel u) => u.email.toLowerCase() == norm || u.handle == norm,
      orElse: () => store.users.first,
    );
    store.activeUser = user;
    return AuthResult(user: user, token: 'offline_local_token');
  }

  @override
  Future<AuthResult> createAccount({
    required String displayName,
    required String handle,
    required String email,
    required String password,
  }) async {
    final String cleanHandle = handle.trim().replaceFirst(RegExp(r'^@'), '');
    final UserModel created = UserModel(
      id: '${store.users.length + 1}',
      displayName: displayName.trim(),
      handle: cleanHandle,
      bio: 'Offline exhibition account',
      email: email.trim(),
      avatarColor: UserModel.colorForHandle(cleanHandle),
      bannerColor: const Color(0xFF15202B),
      verified: false,
    );
    store.users.add(created);
    store.activeUser = created;
    return AuthResult(user: created, token: 'offline_local_token');
  }

  @override
  Future<AuthResult?> restoreSession() async => null;

  @override
  Future<void> signOut() async {
    store.activeUser = null;
  }
}

class OfflineTimelineRepository implements TimelineRepository {
  OfflineTimelineRepository(this.store);

  final OfflineLocalStore store;

  @override
  Future<TimelinePage> fetchForYouTimeline({
    int offset = 0,
    int limit = 20,
  }) async {
    final List<TweetModel> slice = store.tweets
        .skip(offset)
        .take(limit)
        .toList();
    return TimelinePage(tweets: slice, total: store.tweets.length);
  }

  @override
  Future<TimelinePage> fetchFollowingTimeline({
    int offset = 0,
    int limit = 20,
  }) async {
    final String? me = store.activeUser?.handle;
    final List<TweetModel> filtered = store.tweets
        .where(
          (TweetModel t) =>
              t.authorHandle == me ||
              store._followingHandles.contains(t.authorHandle),
        )
        .toList();
    return TimelinePage(
      tweets: filtered.skip(offset).take(limit).toList(),
      total: filtered.length,
    );
  }

  @override
  Future<TweetModel> createTweet({required String body}) async {
    final UserModel me = store.activeUser ?? store.users.first;
    final TweetModel created = TweetModel(
      id: '${++store._nextTweetId}',
      authorId: me.id,
      authorName: me.displayName,
      authorHandle: me.handle,
      authorAvatarColor: me.avatarColor,
      authorVerified: me.verified,
      body: body.trim(),
      createdAt: DateTime.now(),
    );
    store.tweets.insert(0, created);
    return created;
  }

  @override
  Future<void> deleteTweet(String tweetId) async {
    final int idx = store.tweets.indexWhere((TweetModel t) => t.id == tweetId);
    if (idx < 0) throw const ApiException(message: 'Tweet not found.');
    store._undoStack.add(store.tweets.removeAt(idx));
  }

  @override
  Future<TweetModel> undoDeleteTweet() async {
    if (store._undoStack.isEmpty) {
      throw const ApiException(message: 'Nothing to undo.');
    }
    final TweetModel restored = store._undoStack.removeLast();
    store.tweets.insert(0, restored);
    return restored;
  }

  @override
  Future<TweetModel> toggleLike(TweetModel tweet) async {
    final bool next = !tweet.isLiked;
    final TweetModel updated = tweet.copyWith(
      isLiked: next,
      likeCount: (tweet.likeCount + (next ? 1 : -1)).clamp(0, 999999),
    );
    _replace(updated);
    return updated;
  }

  @override
  Future<TweetModel> toggleRepost(TweetModel tweet) async {
    final bool next = !tweet.isReposted;
    final TweetModel updated = tweet.copyWith(
      isReposted: next,
      repostCount: (tweet.repostCount + (next ? 1 : -1)).clamp(0, 999999),
    );
    _replace(updated);
    return updated;
  }

  @override
  Future<TweetModel> toggleBookmark(TweetModel tweet) async {
    final TweetModel updated = tweet.copyWith(
      isBookmarked: !tweet.isBookmarked,
    );
    _replace(updated);
    return updated;
  }

  void _replace(TweetModel updated) {
    final int idx = store.tweets.indexWhere(
      (TweetModel t) => t.id == updated.id,
    );
    if (idx >= 0) store.tweets[idx] = updated;
  }

  @override
  Future<List<TweetModel>> fetchBookmarks() async => store.tweets
      .where((TweetModel t) => t.isBookmarked)
      .toList(growable: false);

  @override
  Future<TweetModel> fetchTweetById(String tweetId) async {
    return store.tweets.firstWhere(
      (TweetModel t) => t.id == tweetId,
      orElse: () => throw const ApiException(message: 'Tweet not found.'),
    );
  }

  @override
  Future<List<ReplyNode>> fetchReplies(String tweetId) async =>
      store.replies[tweetId] ?? const <ReplyNode>[];

  @override
  Future<ReplyNode> addReply({
    required String parentTweetId,
    required String body,
  }) async {
    final UserModel me = store.activeUser ?? store.users.first;
    final TweetModel replyTweet = TweetModel(
      id: '${++store._nextReplyId}',
      authorId: me.id,
      authorName: me.displayName,
      authorHandle: me.handle,
      authorAvatarColor: me.avatarColor,
      authorVerified: me.verified,
      body: body.trim(),
      createdAt: DateTime.now(),
    );
    final ReplyNode node = ReplyNode(tweet: replyTweet);
    store.replies.putIfAbsent(parentTweetId, () => <ReplyNode>[]).add(node);
    final int idx = store.tweets.indexWhere(
      (TweetModel t) => t.id == parentTweetId,
    );
    if (idx >= 0) {
      store.tweets[idx] = store.tweets[idx].copyWith(
        replyCount: store.tweets[idx].replyCount + 1,
      );
    }
    return node;
  }
}

class OfflineExploreRepository implements ExploreRepository {
  OfflineExploreRepository(this.store);

  final OfflineLocalStore store;

  @override
  Future<List<TrendModel>> fetchTrends() async {
    final Map<String, int> counts = <String, int>{};
    final RegExp tagRe = RegExp(r'#([A-Za-z0-9_]+)');
    for (final TweetModel t in store.tweets) {
      for (final RegExpMatch m in tagRe.allMatches(t.body)) {
        final String tag = m.group(1)!.toLowerCase();
        counts[tag] = (counts[tag] ?? 0) + 1;
      }
    }
    final List<MapEntry<String, int>> sorted = counts.entries.toList()
      ..sort((a, b) => b.value.compareTo(a.value));
    return sorted
        .map(
          (e) => TrendModel(
            id: 'trend_${e.key}',
            category: 'Offline Preview',
            topic: '#${e.key}',
            postCountLabel: '${e.value} posts',
          ),
        )
        .toList(growable: false);
  }

  @override
  Future<List<String>> autocomplete(String query) async {
    final String q = query.trim().toLowerCase().replaceFirst(RegExp(r'^@'), '');
    if (q.isEmpty) return const <String>[];
    return store.users
        .where((UserModel u) => u.handle.toLowerCase().startsWith(q))
        .map((UserModel u) => '@${u.handle}')
        .toList(growable: false);
  }

  @override
  Future<List<TweetModel>> searchTweets(String query) async {
    final String q = query.trim().toLowerCase();
    return store.tweets
        .where((TweetModel t) => t.body.toLowerCase().contains(q))
        .toList(growable: false);
  }

  @override
  Future<UserModel?> searchUserExact(String handle) async {
    final String q = handle.trim().toLowerCase().replaceFirst(
      RegExp(r'^@'),
      '',
    );
    for (final UserModel u in store.users) {
      if (u.handle.toLowerCase() == q) return u;
    }
    return null;
  }
}

class OfflineNotificationRepository implements NotificationRepository {
  OfflineNotificationRepository(this.store);

  final OfflineLocalStore store;

  @override
  Future<List<NotificationModel>> fetchNotifications() async =>
      List<NotificationModel>.from(store.notifications);

  @override
  Future<void> markRead(String notificationId) async {
    for (int i = 0; i < store.notifications.length; i++) {
      if (store.notifications[i].id == notificationId) {
        store.notifications[i] = store.notifications[i].copyWith(isRead: true);
      }
    }
  }

  @override
  Future<void> markAllRead() async {
    for (int i = 0; i < store.notifications.length; i++) {
      store.notifications[i] = store.notifications[i].copyWith(isRead: true);
    }
  }
}

class OfflineMessageRepository implements MessageRepository {
  OfflineMessageRepository(this.store);

  final OfflineLocalStore store;

  @override
  Future<List<ConversationModel>> fetchConversations() async =>
      List<ConversationModel>.from(store.conversations);

  @override
  Future<ConversationModel> createOrOpenConversation(String peerHandle) async {
    final String clean = peerHandle.trim().toLowerCase().replaceFirst(
      RegExp(r'^@'),
      '',
    );
    for (final ConversationModel c in store.conversations) {
      if (c.peerHandle.toLowerCase() == clean) return c;
    }
    final UserModel peer = store.users.firstWhere(
      (UserModel u) => u.handle.toLowerCase() == clean,
      orElse: () => throw const ApiException(message: 'User not found.'),
    );
    final ConversationModel created = ConversationModel(
      id: '${store.conversations.length + 1}',
      peerName: peer.displayName,
      peerHandle: peer.handle,
      peerColor: peer.avatarColor,
      peerVerified: peer.verified,
      messages: const <ChatMessageModel>[],
    );
    store.conversations.insert(0, created);
    return created;
  }

  @override
  Future<List<ChatMessageModel>> fetchMessages({
    required String conversationId,
    required String currentUserId,
  }) async {
    final ConversationModel conv = store.conversations.firstWhere(
      (ConversationModel c) => c.id == conversationId,
      orElse: () => const ConversationModel(
        id: '',
        peerName: '',
        peerHandle: '',
        peerColor: Color(0xFF1D9BF0),
        peerVerified: false,
        messages: <ChatMessageModel>[],
      ),
    );
    return conv.messages;
  }

  @override
  Future<ChatMessageModel> sendMessage({
    required String conversationId,
    required String currentUserId,
    required String text,
  }) async {
    final ChatMessageModel msg = ChatMessageModel(
      id: '${++store._nextMsgId}',
      senderId: currentUserId,
      senderHandle: store.activeUser?.handle ?? 'me',
      text: text.trim(),
      sentAt: DateTime.now(),
      isMe: true,
    );
    final int idx = store.conversations.indexWhere(
      (ConversationModel c) => c.id == conversationId,
    );
    if (idx >= 0) {
      final ConversationModel cur = store.conversations[idx];
      store.conversations[idx] = cur.copyWith(
        messages: <ChatMessageModel>[...cur.messages, msg],
      );
    }
    return msg;
  }
}

class OfflineProfileRepository implements ProfileRepository {
  OfflineProfileRepository(this.store);

  final OfflineLocalStore store;

  @override
  Future<UserModel> fetchUserByHandle(String handle) async {
    final String clean = handle.trim().toLowerCase().replaceFirst(
      RegExp(r'^@'),
      '',
    );
    final UserModel u = store.users.firstWhere(
      (UserModel item) => item.handle.toLowerCase() == clean,
      orElse: () => throw const ApiException(message: 'User not found.'),
    );
    return u.copyWith(isFollowing: store._followingHandles.contains(u.handle));
  }

  @override
  Future<UserModel> updateCurrentUserProfile({
    required String displayName,
    required String bio,
  }) async {
    final UserModel cur = store.activeUser ?? store.users.first;
    final UserModel updated = cur.copyWith(
      displayName: displayName.trim(),
      bio: bio.trim(),
    );
    store.activeUser = updated;
    final int idx = store.users.indexWhere((UserModel u) => u.id == cur.id);
    if (idx >= 0) store.users[idx] = updated;
    return updated;
  }

  @override
  Future<List<TweetModel>> fetchUserPosts(String handle) async {
    final String clean = handle.trim().toLowerCase().replaceFirst(
      RegExp(r'^@'),
      '',
    );
    return store.tweets
        .where((TweetModel t) => t.authorHandle.toLowerCase() == clean)
        .toList(growable: false);
  }

  @override
  Future<List<UserModel>> fetchFollowers(String handle) async => store.users
      .where((UserModel u) => u.handle != handle)
      .take(1)
      .toList(growable: false);

  @override
  Future<List<UserModel>> fetchFollowing(String handle) async => store.users
      .where((UserModel u) => store._followingHandles.contains(u.handle))
      .toList(growable: false);

  @override
  Future<bool> toggleFollow(String handle, bool currentlyFollowing) async {
    final String clean = handle.trim().replaceFirst(RegExp(r'^@'), '');
    if (currentlyFollowing) {
      store._followingHandles.remove(clean);
    } else {
      store._followingHandles.add(clean);
    }
    return !currentlyFollowing;
  }

  @override
  Future<List<UserModel>> fetchSuggestedUsers() async {
    final String? me = store.activeUser?.handle;
    return store.users
        .where((UserModel u) => u.handle != me)
        .toList(growable: false);
  }
}
