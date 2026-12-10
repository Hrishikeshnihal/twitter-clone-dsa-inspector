import '../core/constants/api_endpoints.dart';
import '../core/networking/api_client.dart';
import '../models/tweet_model.dart';
import '../models/user_model.dart';

abstract class ProfileRepository {
  Future<UserModel> fetchUserByHandle(String handle);
  Future<UserModel> updateCurrentUserProfile({
    required String displayName,
    required String bio,
  });
  Future<List<TweetModel>> fetchUserPosts(String handle);
  Future<List<UserModel>> fetchFollowers(String handle);
  Future<List<UserModel>> fetchFollowing(String handle);
  Future<bool> toggleFollow(String handle, bool currentlyFollowing);
  Future<List<UserModel>> fetchSuggestedUsers();
}

class ApiProfileRepository implements ProfileRepository {
  ApiProfileRepository({required this._client});

  final ApiClient _client;

  @override
  Future<UserModel> fetchUserByHandle(String handle) async {
    final String clean = handle.trim().replaceFirst(RegExp(r'^@'), '');
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.userProfile(clean),
    );
    return UserModel.fromJson(
      (res['user'] as Map<String, dynamic>?) ?? <String, dynamic>{},
    );
  }

  @override
  Future<UserModel> updateCurrentUserProfile({
    required String displayName,
    required String bio,
  }) async {
    final Map<String, dynamic> res = await _client.patch(
      ApiEndpoints.updateMe,
      body: <String, dynamic>{
        'display_name': displayName.trim(),
        'bio': bio.trim(),
      },
    );
    return UserModel.fromJson(
      (res['user'] as Map<String, dynamic>?) ?? <String, dynamic>{},
    );
  }

  @override
  Future<List<TweetModel>> fetchUserPosts(String handle) async {
    final String clean = handle.trim().replaceFirst(RegExp(r'^@'), '');
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.userPosts(clean),
    );
    final List<dynamic> raw = (res['tweets'] as List<dynamic>?) ?? <dynamic>[];
    return raw
        .whereType<Map<String, dynamic>>()
        .map(TweetModel.fromJson)
        .toList(growable: false);
  }

  @override
  Future<List<UserModel>> fetchFollowers(String handle) async {
    final String clean = handle.trim().replaceFirst(RegExp(r'^@'), '');
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.userFollowers(clean),
    );
    final List<dynamic> raw = (res['users'] as List<dynamic>?) ?? <dynamic>[];
    return raw
        .whereType<Map<String, dynamic>>()
        .map(UserModel.fromJson)
        .toList(growable: false);
  }

  @override
  Future<List<UserModel>> fetchFollowing(String handle) async {
    final String clean = handle.trim().replaceFirst(RegExp(r'^@'), '');
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.userFollowing(clean),
    );
    final List<dynamic> raw = (res['users'] as List<dynamic>?) ?? <dynamic>[];
    return raw
        .whereType<Map<String, dynamic>>()
        .map(UserModel.fromJson)
        .toList(growable: false);
  }

  @override
  Future<bool> toggleFollow(String handle, bool currentlyFollowing) async {
    final String clean = handle.trim().replaceFirst(RegExp(r'^@'), '');
    final Map<String, dynamic> res = currentlyFollowing
        ? await _client.delete(ApiEndpoints.followUser(clean))
        : await _client.post(ApiEndpoints.followUser(clean));
    return res['following'] as bool? ?? !currentlyFollowing;
  }

  @override
  Future<List<UserModel>> fetchSuggestedUsers() async {
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.recommendationsUsers,
    );
    final List<dynamic> raw =
        (res['recommendations'] as List<dynamic>?) ?? <dynamic>[];
    return raw
        .whereType<Map<String, dynamic>>()
        .map(UserModel.fromJson)
        .toList(growable: false);
  }
}
