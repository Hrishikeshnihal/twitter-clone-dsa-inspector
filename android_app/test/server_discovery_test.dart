import 'dart:convert';

import 'package:chronicle_android/core/networking/api_client.dart';
import 'package:chronicle_android/core/networking/token_storage.dart';
import 'package:chronicle_android/providers/app_state.dart';
import 'package:chronicle_android/services/discovery_service.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';

void main() {
  group('DiscoveryService & Server Switching', () {
    test('parseQrOrUrl parses xclone://connect and http URLs', () {
      expect(
        DiscoveryService.parseQrOrUrl(
          'xclone://connect?url=http%3A%2F%2F10.171.15.212%3A8080',
        ),
        'http://10.171.15.212:8080',
      );
      expect(
        DiscoveryService.parseQrOrUrl('http://192.168.1.5:8080/'),
        'http://192.168.1.5:8080',
      );
      expect(DiscoveryService.parseQrOrUrl('not a url'), isNull);
    });

    test('verifyServer validates /health response', () async {
      final MockClient mock = MockClient((http.Request req) async {
        if (req.url.path == '/health') {
          return http.Response(
            jsonEncode(<String, dynamic>{
              'status': 'ok',
              'project': 'Zeal College X-Clone',
              'users': 5,
              'tweets': 7,
            }),
            200,
          );
        }
        return http.Response('{}', 404);
      });

      final DiscoveredServer? info = await DiscoveryService.verifyServer(
        'http://10.171.15.212:8080',
        httpClient: mock,
      );
      expect(info, isNotNull);
      expect(info!.usersCount, 5);
      expect(info.tweetsCount, 7);
    });

    test('updateServerUrl clears auth token when switching servers', () async {
      final InMemoryTokenStorage storage = InMemoryTokenStorage();
      final MockClient mock = MockClient((http.Request req) async {
        if (req.url.path == '/api/v1/auth/login') {
          return http.Response(
            jsonEncode(<String, dynamic>{
              'token': 'tok_server_a',
              'user': <String, dynamic>{
                'id': 1,
                'handle': 'ada_lovelace',
                'display_name': 'Ada Lovelace',
              },
            }),
            200,
          );
        }
        return http.Response(jsonEncode(<String, dynamic>{}), 200);
      });

      final AppState state = AppState(
        apiClient: ApiClient(baseUrl: 'http://10.0.0.1:8080', httpClient: mock),
        tokenStorage: storage,
        enableWebSocket: false,
      );

      expect(
        await state.signIn(email: 'ada@zeal.edu', password: 'Password#2026'),
        isTrue,
      );
      expect(await storage.readToken(), 'tok_server_a');

      await state.updateServerUrl('http://10.0.0.2:8080');
      expect(state.isAuthenticated, isFalse);
      expect(await storage.readToken(), isNull);
      expect(await storage.readServerUrl(), 'http://10.0.0.2:8080');
    });
  });
}
