import 'dart:convert';

import 'package:chronicle_android/core/networking/api_client.dart';
import 'package:chronicle_android/core/networking/token_storage.dart';
import 'package:chronicle_android/core/theme/x_theme.dart';
import 'package:chronicle_android/features/messages/chat_screen.dart';
import 'package:chronicle_android/features/profile/profile_screen.dart';
import 'package:chronicle_android/providers/app_state.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';

class _MemStorage extends InMemoryTokenStorage {}

AppState _makeTestState({
  bool failProfileOnce = false,
  bool failSendMessage = false,
}) {
  bool failedOnce = false;
  final List<Map<String, dynamic>> serverMessages = <Map<String, dynamic>>[
    <String, dynamic>{
      'id': 1,
      'sender_id': 2,
      'recipient_id': 1,
      'body': 'Existing history message',
      'sent_at_ms': 1796244700000,
      'delivered': true,
    },
  ];

  final MockClient mock = MockClient((http.Request req) async {
    if (req.url.path == '/api/v1/auth/login') {
      return http.Response(
        jsonEncode(<String, dynamic>{
          'token': 'tok_1',
          'user': <String, dynamic>{
            'id': 1,
            'handle': 'ada_lovelace',
            'display_name': 'Ada Lovelace',
            'bio': 'Math',
            'verified': true,
          },
        }),
        200,
      );
    }
    if (req.url.path == '/api/v1/users/alan_turing') {
      if (failProfileOnce && !failedOnce) {
        failedOnce = true;
        return http.Response(
          jsonEncode(<String, dynamic>{'error': 'Temporary server error'}),
          500,
        );
      }
      return http.Response(
        jsonEncode(<String, dynamic>{
          'user': <String, dynamic>{
            'id': 2,
            'handle': 'alan_turing',
            'display_name': 'Alan Turing',
            'bio': 'Computability',
            'verified': true,
            'followers_count': 1,
            'following_count': 2,
            'created_at_ms': 1796239900524,
            'is_following': true,
          },
        }),
        200,
      );
    }
    if (req.url.path == '/api/v1/users/alan_turing/posts') {
      return http.Response(
        jsonEncode(<String, dynamic>{
          'tweets': <dynamic>[
            <String, dynamic>{
              'id': 2,
              'author_id': 2,
              'author_handle': 'alan_turing',
              'author_name': 'Alan Turing',
              'author_verified': true,
              'body': 'SortedPriorityQueue post',
              'media_label': '',
              'created_at_ms': 1796239900524,
              'reply_count': 0,
              'repost_count': 0,
              'like_count': 1,
              'view_count': 1,
              'is_liked': false,
              'is_reposted': false,
              'is_bookmarked': false,
            },
          ],
        }),
        200,
      );
    }
    if (req.url.path == '/api/v1/conversations' && req.method == 'POST') {
      return http.Response(
        jsonEncode(<String, dynamic>{
          'conversation_id': 2,
          'peer': <String, dynamic>{
            'id': 2,
            'handle': 'alan_turing',
            'display_name': 'Alan Turing',
            'bio': 'Computability',
            'verified': true,
          },
        }),
        201,
      );
    }
    if (req.url.path == '/api/v1/conversations' && req.method == 'GET') {
      return http.Response(
        jsonEncode(<String, dynamic>{
          'conversations': <dynamic>[
            <String, dynamic>{
              'id': 2,
              'peer': <String, dynamic>{
                'id': 2,
                'handle': 'alan_turing',
                'display_name': 'Alan Turing',
                'bio': 'Computability',
                'verified': true,
              },
            },
          ],
        }),
        200,
      );
    }
    if (req.url.path == '/api/v1/conversations/2/messages' &&
        req.method == 'GET') {
      return http.Response(
        jsonEncode(<String, dynamic>{'messages': serverMessages}),
        200,
      );
    }
    if (req.url.path == '/api/v1/conversations/2/messages' &&
        req.method == 'POST') {
      if (failSendMessage) {
        return http.Response(
          jsonEncode(<String, dynamic>{'error': 'Message rejected by server'}),
          500,
        );
      }
      final Map<String, dynamic> body =
          jsonDecode(req.body) as Map<String, dynamic>;
      final Map<String, dynamic> created = <String, dynamic>{
        'id': serverMessages.length + 1,
        'sender_id': 1,
        'recipient_id': 2,
        'body': body['body'],
        'sent_at_ms': 1796244764083,
        'delivered': true,
      };
      serverMessages.add(created);
      return http.Response(
        jsonEncode(<String, dynamic>{'message': created}),
        201,
      );
    }
    return http.Response(jsonEncode(<String, dynamic>{}), 200);
  });

  final ApiClient client = ApiClient(
    baseUrl: 'http://127.0.0.1:8080',
    httpClient: mock,
  );
  return AppState(
    apiClient: client,
    tokenStorage: _MemStorage(),
    enableWebSocket: false,
  );
}

void main() {
  group('Profile & Direct Messaging regression tests', () {
    testWidgets(
      'ProfileScreen renders another user profile and opens Message chat',
      (WidgetTester tester) async {
        final AppState state = _makeTestState();
        await state.signIn(email: 'ada@zeal.edu', password: 'Password#2026');

        await tester.pumpWidget(
          AppStateScope(
            state: state,
            child: MaterialApp(
              theme: XTheme.dark(),
              home: const ProfileScreen(handle: '@alan_turing'),
            ),
          ),
        );
        await tester.pump();
        await tester.pump(const Duration(milliseconds: 100));

        expect(find.text('Alan Turing'), findsWidgets);
        expect(find.text('@alan_turing'), findsOneWidget);
        expect(find.text('SortedPriorityQueue post'), findsOneWidget);
        expect(find.byTooltip('Message'), findsOneWidget);

        // Tap Message button -> creates/opens conversation -> navigates to ChatScreen
        await tester.tap(find.byTooltip('Message'));
        await tester.pump();
        await tester.pump(const Duration(milliseconds: 100));
        await tester.pump(const Duration(milliseconds: 200));

        expect(find.byType(ChatScreen), findsOneWidget);
        expect(find.text('Existing history message'), findsOneWidget);

        // Send a message in ChatScreen
        await tester.enterText(find.byType(TextField), 'Hello Alan from test!');
        await tester.tap(find.byIcon(Icons.send_rounded));
        await tester.pump();
        await tester.pump(const Duration(milliseconds: 100));

        expect(find.text('Hello Alan from test!'), findsOneWidget);
      },
    );

    testWidgets('ProfileScreen shows Retry error UI instead of black screen', (
      WidgetTester tester,
    ) async {
      final AppState state = _makeTestState(failProfileOnce: true);
      await state.signIn(email: 'ada@zeal.edu', password: 'Password#2026');

      await tester.pumpWidget(
        AppStateScope(
          state: state,
          child: MaterialApp(
            theme: XTheme.dark(),
            home: const ProfileScreen(handle: 'alan_turing'),
          ),
        ),
      );
      await tester.pump();
      await tester.pump(const Duration(milliseconds: 100));

      expect(find.text('Temporary server error'), findsOneWidget);
      expect(find.text('Retry'), findsOneWidget);

      await tester.tap(find.text('Retry'));
      await tester.pump();
      await tester.pump(const Duration(milliseconds: 100));

      expect(find.text('Alan Turing'), findsWidgets);
      expect(find.text('SortedPriorityQueue post'), findsOneWidget);
    });

    testWidgets(
      'ChatScreen shows error and does not add message when server rejects',
      (WidgetTester tester) async {
        final AppState state = _makeTestState(failSendMessage: true);
        await state.signIn(email: 'ada@zeal.edu', password: 'Password#2026');
        final conv = await state.createOrOpenConversation('alan_turing');

        await tester.pumpWidget(
          AppStateScope(
            state: state,
            child: MaterialApp(
              theme: XTheme.dark(),
              home: ChatScreen(conversationId: conv.id),
            ),
          ),
        );
        await tester.pump();
        await tester.pump(const Duration(milliseconds: 100));

        await tester.enterText(find.byType(TextField), 'Should fail');
        await tester.tap(find.byIcon(Icons.send_rounded));
        await tester.pump();
        await tester.pump(const Duration(milliseconds: 100));

        expect(find.text('Message rejected by server'), findsOneWidget);
        expect(
          find.descendant(
            of: find.byType(ListView),
            matching: find.text('Should fail'),
          ),
          findsNothing,
        );
      },
    );
  });
}
