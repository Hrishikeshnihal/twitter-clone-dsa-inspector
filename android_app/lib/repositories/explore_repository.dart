import '../core/constants/api_endpoints.dart';
import '../core/networking/api_client.dart';
import '../models/trend_model.dart';
import '../models/tweet_model.dart';
import '../models/user_model.dart';

abstract class ExploreRepository {
  Future<List<TrendModel>> fetchTrends();
  Future<List<String>> autocomplete(String query);
  Future<List<TweetModel>> searchTweets(String query);
  Future<UserModel?> searchUserExact(String handle);
}

class ApiExploreRepository implements ExploreRepository {
  ApiExploreRepository({required this._client});

  final ApiClient _client;

  @override
  Future<List<TrendModel>> fetchTrends() async {
    final Map<String, dynamic> res = await _client.get(ApiEndpoints.trending);
    final List<dynamic> raw = (res['trends'] as List<dynamic>?) ?? <dynamic>[];
    return raw
        .whereType<Map<String, dynamic>>()
        .map(TrendModel.fromJson)
        .toList(growable: false);
  }

  @override
  Future<List<String>> autocomplete(String query) async {
    final String q = query.trim().replaceFirst(RegExp(r'^@'), '');
    if (q.isEmpty) return const <String>[];
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.searchSuggestions,
      queryParameters: <String, String>{'q': q},
      maxRetries: 0,
    );
    final List<dynamic> raw =
        (res['suggestions'] as List<dynamic>?) ?? <dynamic>[];
    return raw
        .whereType<String>()
        .map((String h) => '@$h')
        .toList(growable: false);
  }

  @override
  Future<List<TweetModel>> searchTweets(String query) async {
    final String q = query.trim();
    if (q.isEmpty) return const <TweetModel>[];
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.searchTweets,
      queryParameters: <String, String>{'q': q},
    );
    final List<dynamic> raw = (res['tweets'] as List<dynamic>?) ?? <dynamic>[];
    return raw
        .whereType<Map<String, dynamic>>()
        .map(TweetModel.fromJson)
        .toList(growable: false);
  }

  @override
  Future<UserModel?> searchUserExact(String handle) async {
    final String q = handle.trim().replaceFirst(RegExp(r'^@'), '');
    if (q.isEmpty) return null;
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.searchUsers,
      queryParameters: <String, String>{'q': q},
    );
    if (res['found'] == true && res['user'] is Map<String, dynamic>) {
      return UserModel.fromJson(res['user'] as Map<String, dynamic>);
    }
    return null;
  }
}
