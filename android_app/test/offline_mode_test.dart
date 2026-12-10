import 'package:flutter_test/flutter_test.dart';
import 'package:chronicle_android/core/networking/api_client.dart';
import 'package:chronicle_android/core/networking/token_storage.dart';
import 'package:chronicle_android/models/message_model.dart';
import 'package:chronicle_android/models/tweet_model.dart';
import 'package:chronicle_android/models/user_model.dart';
import 'package:chronicle_android/providers/app_state.dart';

class _InMemoryTokenStorage implements TokenStorage {
  String? _token;
  String? _serverUrl;
  String? _tokenServerUrl;

  @override
  Future<void> clearToken() async {
    _token = null;
    _tokenServerUrl = null;
  }

  @override
  Future<String?> readServerUrl() async => _serverUrl;

  @override
  Future<String?> readToken() async => _token;

  @override
  Future<String?> readTokenServerUrl() async => _tokenServerUrl;

  @override
  Future<void> writeServerUrl(String url) async => _serverUrl = url;

  @override
  Future<void> writeToken(String token) async => _token = token;

  @override
  Future<void> writeTokenServerUrl(String url) async => _tokenServerUrl = url;
}

void main() {
  test(
    'AppState Offline Mode supports posting, liking, deleting, undoing, searching, DMs, and switching back to API mode',
    () async {
      final AppState state = AppState(
        apiClient: ApiClient(baseUrl: 'http://127.0.0.1:8080'),
        tokenStorage: _InMemoryTokenStorage(),
        enableWebSocket: false,
      );

      expect(state.isOfflineMode, isFalse);
      expect(state.isAuthenticated, isFalse);

      await state.enterOfflineMode();
      expect(state.isOfflineMode, isTrue);
      expect(state.isAuthenticated, isTrue);
      expect(state.currentUser?.handle, 'ada_lovelace');
      expect(state.forYouTweets, isNotEmpty);

      final int initialCount = state.forYouTweets.length;
      final TweetModel createdTweet = await state.createTweet(
        body: 'Testing offline #dsa mode on Android!',
      );
      expect(state.forYouTweets.length, initialCount + 1);
      expect(createdTweet.body, 'Testing offline #dsa mode on Android!');

      await state.toggleLike(createdTweet);
      expect(state.forYouTweets.first.isLiked, isTrue);
      expect(state.forYouTweets.first.likeCount, 1);

      await state.deleteTweet(createdTweet.id);
      expect(state.forYouTweets.length, initialCount);

      final TweetModel restored = await state.undoDeleteTweet();
      expect(restored.id, createdTweet.id);
      expect(state.forYouTweets.length, initialCount + 1);

      final UserModel? exactUser = await state.searchUserExact('alan_turing');
      expect(exactUser?.handle, 'alan_turing');

      final ConversationModel conv = await state.createOrOpenConversation(
        'alan_turing',
      );
      final ChatMessageModel sent = await state.sendMessage(
        conversationId: conv.id,
        text: 'Hello offline Alan!',
      );
      expect(sent.text, 'Hello offline Alan!');
      final List<ChatMessageModel> msgs = await state.fetchMessages(conv.id);
      expect(msgs.last.text, 'Hello offline Alan!');

      await state.signOut();
      expect(state.isOfflineMode, isFalse);
      expect(state.isAuthenticated, isFalse);

      await state.enterOfflineMode();
      expect(state.isOfflineMode, isTrue);
      await state.updateServerUrl('http://192.168.1.10:8080');
      expect(state.isOfflineMode, isFalse);
      expect(state.isAuthenticated, isFalse);
    },
  );
}
