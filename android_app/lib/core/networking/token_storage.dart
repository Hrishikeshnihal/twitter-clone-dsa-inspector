import 'package:flutter_secure_storage/flutter_secure_storage.dart';

abstract class TokenStorage {
  Future<String?> readToken();
  Future<void> writeToken(String token);
  Future<void> clearToken();

  Future<String?> readServerUrl() async => null;
  Future<void> writeServerUrl(String url) async {}
  Future<String?> readTokenServerUrl() async => null;
  Future<void> writeTokenServerUrl(String url) async {}
}

class SecureTokenStorage implements TokenStorage {
  SecureTokenStorage({FlutterSecureStorage? storage})
    : _storage = storage ?? const FlutterSecureStorage();

  static const String _tokenKey = 'xclone_session_token';
  static const String _serverUrlKey = 'xclone_last_server_url';
  static const String _tokenServerUrlKey = 'xclone_token_server_url';
  final FlutterSecureStorage _storage;

  @override
  Future<String?> readToken() => _storage.read(key: _tokenKey);

  @override
  Future<void> writeToken(String token) =>
      _storage.write(key: _tokenKey, value: token);

  @override
  Future<void> clearToken() async {
    await _storage.delete(key: _tokenKey);
    await _storage.delete(key: _tokenServerUrlKey);
  }

  @override
  Future<String?> readServerUrl() => _storage.read(key: _serverUrlKey);

  @override
  Future<void> writeServerUrl(String url) =>
      _storage.write(key: _serverUrlKey, value: url);

  @override
  Future<String?> readTokenServerUrl() =>
      _storage.read(key: _tokenServerUrlKey);

  @override
  Future<void> writeTokenServerUrl(String url) =>
      _storage.write(key: _tokenServerUrlKey, value: url);
}

class InMemoryTokenStorage implements TokenStorage {
  String? _token;
  String? _serverUrl;
  String? _tokenServerUrl;

  @override
  Future<String?> readToken() async => _token;

  @override
  Future<void> writeToken(String token) async => _token = token;

  @override
  Future<void> clearToken() async {
    _token = null;
    _tokenServerUrl = null;
  }

  @override
  Future<String?> readServerUrl() async => _serverUrl;

  @override
  Future<void> writeServerUrl(String url) async => _serverUrl = url;

  @override
  Future<String?> readTokenServerUrl() async => _tokenServerUrl;

  @override
  Future<void> writeTokenServerUrl(String url) async => _tokenServerUrl = url;
}
