import 'dart:async';
import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:web_socket_channel/web_socket_channel.dart';

import '../core/constants/api_endpoints.dart';

enum WsConnectionStatus { disconnected, connecting, connected }

/// Authenticated WebSocket client for `/ws/v1/stream`.
///
/// Uses first-frame JSON token authentication (never puts tokens in URLs)
/// and bounded exponential backoff reconnection.
class WsService {
  WsService({required this.onEvent, this.onReconnected, this.onAuthFailed});

  final void Function(Map<String, dynamic> event) onEvent;
  final VoidCallback? onReconnected;
  final VoidCallback? onAuthFailed;

  final ValueNotifier<WsConnectionStatus> status =
      ValueNotifier<WsConnectionStatus>(WsConnectionStatus.disconnected);

  WebSocketChannel? _channel;
  StreamSubscription<dynamic>? _sub;
  Timer? _reconnectTimer;
  String? _baseUrl;
  String? _token;
  int _backoffSeconds = 1;
  bool _hasConnectedOnce = false;
  bool _intentionalClose = false;
  bool _disposed = false;

  Future<void> connect({required String baseUrl, required String token}) async {
    if (_disposed || token.isEmpty) return;
    _baseUrl = baseUrl;
    _token = token;
    _intentionalClose = false;
    _backoffSeconds = 1;
    await _openSocket();
  }

  Future<void> disconnect() async {
    _intentionalClose = true;
    _hasConnectedOnce = false;
    _reconnectTimer?.cancel();
    await _sub?.cancel();
    await _channel?.sink.close();
    _channel = null;
    _sub = null;
    status.value = WsConnectionStatus.disconnected;
  }

  Future<void> _openSocket() async {
    if (_disposed || _intentionalClose || _baseUrl == null || _token == null) {
      return;
    }

    _reconnectTimer?.cancel();
    await _sub?.cancel();
    await _channel?.sink.close();

    status.value = WsConnectionStatus.connecting;

    final Uri httpUri = Uri.parse(_baseUrl!);
    final String wsScheme = httpUri.scheme == 'https' ? 'wss' : 'ws';
    final Uri wsUri = Uri(
      scheme: wsScheme,
      host: httpUri.host,
      port: httpUri.hasPort ? httpUri.port : (wsScheme == 'wss' ? 443 : 80),
      path: ApiEndpoints.wsStream,
    );

    try {
      final WebSocketChannel channel = WebSocketChannel.connect(wsUri);
      _channel = channel;
      await channel.ready;

      _sub = channel.stream.listen(
        (dynamic raw) {
          if (raw is! String) return;
          try {
            final dynamic decoded = jsonDecode(raw);
            if (decoded is! Map<String, dynamic>) return;
            final String? eventName = decoded['event'] as String?;

            if (eventName == 'auth_required') {
              channel.sink.add(
                jsonEncode(<String, dynamic>{
                  'type': 'auth',
                  'token': _token,
                  'channels': <String>['timeline', 'notifications', 'messages'],
                }),
              );
              return;
            }

            if (eventName == 'authenticated') {
              final bool wasReconnect = _hasConnectedOnce;
              _hasConnectedOnce = true;
              _backoffSeconds = 1;
              status.value = WsConnectionStatus.connected;
              if (wasReconnect) {
                onReconnected?.call();
              }
              return;
            }

            if (eventName == 'auth_error') {
              _intentionalClose = true;
              status.value = WsConnectionStatus.disconnected;
              onAuthFailed?.call();
              return;
            }

            onEvent(decoded);
          } catch (_) {
            // Ignore malformed JSON frames.
          }
        },
        onDone: _scheduleReconnect,
        onError: (_) => _scheduleReconnect(),
        cancelOnError: true,
      );
    } catch (_) {
      _scheduleReconnect();
    }
  }

  void _scheduleReconnect() {
    if (_disposed || _intentionalClose) return;
    status.value = WsConnectionStatus.disconnected;
    _reconnectTimer?.cancel();
    final int delay = _backoffSeconds;
    _backoffSeconds = (_backoffSeconds * 2).clamp(1, 16);
    _reconnectTimer = Timer(Duration(seconds: delay), _openSocket);
  }

  void dispose() {
    _disposed = true;
    _intentionalClose = true;
    _reconnectTimer?.cancel();
    _sub?.cancel();
    _channel?.sink.close();
    status.dispose();
  }
}
