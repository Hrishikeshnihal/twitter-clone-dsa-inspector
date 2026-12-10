import '../core/constants/api_endpoints.dart';
import '../core/networking/api_client.dart';
import '../core/networking/token_storage.dart';
import '../models/user_model.dart';

class AuthResult {
  const AuthResult({required this.user, required this.token});

  final UserModel user;
  final String token;
}

abstract class AuthRepository {
  Future<AuthResult> signIn({required String email, required String password});

  Future<AuthResult> createAccount({
    required String displayName,
    required String handle,
    required String email,
    required String password,
  });

  Future<AuthResult?> restoreSession();

  Future<void> signOut();
}

class ApiAuthRepository implements AuthRepository {
  ApiAuthRepository({required this._client, required this._tokenStorage});

  final ApiClient _client;
  final TokenStorage _tokenStorage;

  @override
  Future<AuthResult> signIn({
    required String email,
    required String password,
  }) async {
    final Map<String, dynamic> res = await _client.post(
      ApiEndpoints.login,
      body: <String, dynamic>{'email': email.trim(), 'password': password},
    );
    final String token = res['token'] as String? ?? '';
    final UserModel user = UserModel.fromJson(
      (res['user'] as Map<String, dynamic>?) ?? <String, dynamic>{},
    );
    _client.setToken(token);
    await _tokenStorage.writeToken(token);
    return AuthResult(user: user, token: token);
  }

  @override
  Future<AuthResult> createAccount({
    required String displayName,
    required String handle,
    required String email,
    required String password,
  }) async {
    final Map<String, dynamic> res = await _client.post(
      ApiEndpoints.register,
      body: <String, dynamic>{
        'display_name': displayName.trim(),
        'handle': handle.trim().replaceFirst(RegExp(r'^@'), ''),
        'email': email.trim(),
        'password': password,
      },
    );
    final String token = res['token'] as String? ?? '';
    final UserModel user = UserModel.fromJson(
      (res['user'] as Map<String, dynamic>?) ?? <String, dynamic>{},
    );
    _client.setToken(token);
    await _tokenStorage.writeToken(token);
    return AuthResult(user: user, token: token);
  }

  @override
  Future<AuthResult?> restoreSession() async {
    final String? token = await _tokenStorage.readToken();
    if (token == null || token.isEmpty) {
      return null;
    }
    _client.setToken(token);
    try {
      final Map<String, dynamic> res = await _client.get(
        ApiEndpoints.me,
        maxRetries: 0,
      );
      final UserModel user = UserModel.fromJson(
        (res['user'] as Map<String, dynamic>?) ?? <String, dynamic>{},
      );
      return AuthResult(user: user, token: token);
    } catch (_) {
      _client.setToken(null);
      await _tokenStorage.clearToken();
      return null;
    }
  }

  @override
  Future<void> signOut() async {
    try {
      if (_client.bearerToken != null) {
        await _client.post(ApiEndpoints.logout);
      }
    } catch (_) {
      // Always clear local session even if server is unreachable.
    } finally {
      _client.setToken(null);
      await _tokenStorage.clearToken();
    }
  }
}
