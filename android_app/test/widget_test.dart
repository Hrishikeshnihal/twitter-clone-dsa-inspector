import 'dart:convert';

import 'package:chronicle_android/app/app.dart';
import 'package:chronicle_android/core/networking/api_client.dart';
import 'package:chronicle_android/core/networking/api_exception.dart';
import 'package:chronicle_android/core/networking/token_storage.dart';
import 'package:chronicle_android/core/utils/validators.dart';
import 'package:chronicle_android/models/tweet_model.dart';
import 'package:chronicle_android/models/user_model.dart';
import 'package:chronicle_android/providers/app_state.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';

void main() {
  group('Validators', () {
    test('validates email, password, and 280-char tweet limit', () {
      expect(Validators.email('bad'), isNotNull);
      expect(Validators.email('ada@zeal.edu'), isNull);
      expect(Validators.password('short'), isNotNull);
      expect(Validators.password('Password#2026'), isNull);
      expect(Validators.tweetBody('   '), isNotNull);
      expect(Validators.tweetBody('Hello X'), isNull);
      expect(Validators.tweetBody('a' * 281), isNotNull);
    });
  });

  group('Model JSON parsing', () {
    test('parses UserModel and TweetModel from C++ backend JSON', () {
      final UserModel u = UserModel.fromJson(<String, dynamic>{
        'id': 1,
        'handle': 'ada_lovelace',
        'display_name': 'Ada Lovelace',
        'bio': 'Math & Code',
        'verified': true,
        'followers_count': 42,
        'following_count': 7,
        'created_at_ms': 1796223600000,
      });
      expect(u.id, '1');
      expect(u.handle, 'ada_lovelace');
      expect(u.followersCount, 42);

      final TweetModel t = TweetModel.fromJson(<String, dynamic>{
        'id': 10,
        'author_id': 1,
        'author_handle': 'ada_lovelace',
        'author_name': 'Ada Lovelace',
        'author_verified': true,
        'body': 'Testing #CPP',
        'media_label': '',
        'created_at_ms': 1796223600000,
        'reply_count': 2,
        'repost_count': 1,
        'like_count': 5,
        'view_count': 99,
        'is_liked': true,
        'is_reposted': false,
        'is_bookmarked': true,
      });
      expect(t.id, '10');
      expect(t.mediaLabel, isNull);
      expect(t.isLiked, isTrue);
      expect(t.isBookmarked, isTrue);
    });
  });

  group('AppState + ApiClient integration (MockClient)', () {
    test(
      'handles login, session restore, feed pagination, like rollback, WS dedup, and logout',
      () async {
        bool failNextLike = false;
        final MockClient mockHttp = MockClient((http.Request req) async {
          final String path = req.url.path;
          if (path == '/api/v1/auth/login') {
            final Map<String, dynamic> body =
                jsonDecode(req.body) as Map<String, dynamic>;
            if (body['password'] != 'Password#2026') {
              return http.Response(
                jsonEncode(<String, dynamic>{
                  'error': 'Invalid email or password.',
                }),
                401,
              );
            }
            return http.Response(
              jsonEncode(<String, dynamic>{
                'token': 'tok_test_123',
                'user': <String, dynamic>{
                  'id': 1,
                  'handle': 'ada_lovelace',
                  'display_name': 'Ada Lovelace',
                },
              }),
              200,
            );
          }
          if (path == '/api/v1/auth/me') {
            return http.Response(
              jsonEncode(<String, dynamic>{
                'user': <String, dynamic>{
                  'id': 1,
                  'handle': 'ada_lovelace',
                  'display_name': 'Ada Lovelace',
                },
              }),
              200,
            );
          }
          if (path == '/api/v1/feed/for-you') {
            final int offset = int.parse(
              req.url.queryParameters['offset'] ?? '0',
            );
            return http.Response(
              jsonEncode(<String, dynamic>{
                'total': 2,
                'tweets': offset == 0
                    ? <Map<String, dynamic>>[
                        <String, dynamic>{
                          'id': 100,
                          'author_id': 1,
                          'author_handle': 'ada_lovelace',
                          'author_name': 'Ada Lovelace',
                          'body': 'First page tweet',
                          'like_count': 3,
                          'is_liked': false,
                        },
                      ]
                    : <Map<String, dynamic>>[
                        <String, dynamic>{
                          'id': 99,
                          'author_id': 1,
                          'author_handle': 'ada_lovelace',
                          'author_name': 'Ada Lovelace',
                          'body': 'Second page tweet',
                          'like_count': 1,
                          'is_liked': false,
                        },
                      ],
              }),
              200,
            );
          }
          if (path == '/api/v1/feed/following' ||
              path == '/api/v1/notifications' ||
              path == '/api/v1/conversations' ||
              path == '/api/v1/bookmarks' ||
              path == '/api/v1/trending' ||
              path == '/api/v1/recommendations/users') {
            return http.Response(
              jsonEncode(<String, dynamic>{
                'tweets': <dynamic>[],
                'notifications': <dynamic>[],
                'conversations': <dynamic>[],
                'bookmarks': <dynamic>[],
                'trends': <dynamic>[],
                'recommendations': <dynamic>[],
              }),
              200,
            );
          }
          if (path == '/api/v1/tweets/100/like') {
            if (failNextLike) {
              return http.Response(
                jsonEncode(<String, dynamic>{'error': 'Server error'}),
                500,
              );
            }
            return http.Response(
              jsonEncode(<String, dynamic>{
                'tweet': <String, dynamic>{
                  'id': 100,
                  'author_id': 1,
                  'author_handle': 'ada_lovelace',
                  'author_name': 'Ada Lovelace',
                  'body': 'First page tweet',
                  'like_count': 4,
                  'is_liked': true,
                },
              }),
              200,
            );
          }
          if (path == '/api/v1/auth/logout') {
            return http.Response(
              jsonEncode(<String, dynamic>{'logged_out': true}),
              200,
            );
          }
          return http.Response('{}', 200);
        });

        final InMemoryTokenStorage storage = InMemoryTokenStorage();
        final ApiClient client = ApiClient(
          baseUrl: 'http://127.0.0.1:8080',
          httpClient: mockHttp,
        );
        final AppState state = AppState(
          apiClient: client,
          tokenStorage: storage,
          enableWebSocket: false,
        );

        // Failed login
        expect(
          await state.signIn(email: 'ada@zeal.edu', password: 'wrong'),
          isFalse,
        );
        expect(state.authError, 'Invalid email or password.');

        // Valid login
        expect(
          await state.signIn(email: 'ada@zeal.edu', password: 'Password#2026'),
          isTrue,
        );
        expect(await storage.readToken(), 'tok_test_123');
        expect(state.forYouTweets.length, 1);
        expect(state.hasMoreForYou, isTrue);

        // Pagination
        await state.loadMoreForYou();
        expect(state.forYouTweets.length, 2);

        // Optimistic like + rollback on server error
        failNextLike = true;
        await expectLater(
          state.toggleLike(state.forYouTweets.first),
          throwsA(isA<ApiException>()),
        );
        expect(state.forYouTweets.first.isLiked, isFalse);
        expect(state.forYouTweets.first.likeCount, 3);

        // WebSocket duplicate prevention
        state.handleWsEventForTest(<String, dynamic>{
          'event': 'tweet_created',
          'tweet': <String, dynamic>{
            'id': 200,
            'author_id': 2,
            'author_handle': 'alan_turing',
            'author_name': 'Alan Turing',
            'body': 'Live WS tweet',
          },
        });
        state.handleWsEventForTest(<String, dynamic>{
          'event': 'tweet_created',
          'tweet': <String, dynamic>{
            'id': 200,
            'author_id': 2,
            'author_handle': 'alan_turing',
            'author_name': 'Alan Turing',
            'body': 'Live WS tweet',
          },
        });
        expect(
          state.forYouTweets.where((TweetModel t) => t.id == '200').length,
          1,
        );

        // Logout clears state and token
        await state.signOut();
        expect(state.isAuthenticated, isFalse);
        expect(state.forYouTweets, isEmpty);
        expect(await storage.readToken(), isNull);

        state.dispose();
      },
    );
  });

  testWidgets(
    'WelcomeScreen renders Sign in and Create account without Dev Preview',
    (WidgetTester tester) async {
      final AppState state = AppState(
        tokenStorage: InMemoryTokenStorage(),
        enableWebSocket: false,
      );
      await tester.pumpWidget(XCloneApp(skipSplash: true, appState: state));
      expect(
        find.text("See what's happening in the world right now."),
        findsOneWidget,
      );
      expect(find.text('Create account'), findsOneWidget);
      expect(find.text('Sign in'), findsOneWidget);
      expect(find.text('Continue in Dev Preview'), findsNothing);
      state.dispose();
    },
  );
}
