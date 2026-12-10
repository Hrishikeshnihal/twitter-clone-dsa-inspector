import '../core/constants/api_endpoints.dart';
import '../core/networking/api_client.dart';
import '../models/reply_node.dart';
import '../models/tweet_model.dart';

class TimelinePage {
  const TimelinePage({required this.tweets, required this.total});

  final List<TweetModel> tweets;
  final int total;
}

abstract class TimelineRepository {
  Future<TimelinePage> fetchForYouTimeline({int offset = 0, int limit = 20});
  Future<TimelinePage> fetchFollowingTimeline({int offset = 0, int limit = 20});
  Future<TweetModel> createTweet({required String body});
  Future<void> deleteTweet(String tweetId);
  Future<TweetModel> undoDeleteTweet();
  Future<TweetModel> toggleLike(TweetModel tweet);
  Future<TweetModel> toggleRepost(TweetModel tweet);
  Future<TweetModel> toggleBookmark(TweetModel tweet);
  Future<List<TweetModel>> fetchBookmarks();
  Future<TweetModel> fetchTweetById(String tweetId);
  Future<List<ReplyNode>> fetchReplies(String tweetId);
  Future<ReplyNode> addReply({
    required String parentTweetId,
    required String body,
  });
}

class ApiTimelineRepository implements TimelineRepository {
  ApiTimelineRepository({required this._client});

  final ApiClient _client;

  @override
  Future<TimelinePage> fetchForYouTimeline({
    int offset = 0,
    int limit = 20,
  }) async {
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.feedForYou,
      queryParameters: <String, String>{'offset': '$offset', 'limit': '$limit'},
    );
    return _parsePage(res);
  }

  @override
  Future<TimelinePage> fetchFollowingTimeline({
    int offset = 0,
    int limit = 20,
  }) async {
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.feedFollowing,
      queryParameters: <String, String>{'offset': '$offset', 'limit': '$limit'},
    );
    return _parsePage(res);
  }

  TimelinePage _parsePage(Map<String, dynamic> res) {
    final List<dynamic> raw = (res['tweets'] as List<dynamic>?) ?? <dynamic>[];
    final List<TweetModel> tweets = raw
        .whereType<Map<String, dynamic>>()
        .map(TweetModel.fromJson)
        .toList(growable: false);
    final int total = (res['total'] as num?)?.toInt() ?? tweets.length;
    return TimelinePage(tweets: tweets, total: total);
  }

  @override
  Future<TweetModel> createTweet({required String body}) async {
    final Map<String, dynamic> res = await _client.post(
      ApiEndpoints.tweets,
      body: <String, dynamic>{'body': body.trim()},
    );
    return TweetModel.fromJson(
      (res['tweet'] as Map<String, dynamic>?) ?? <String, dynamic>{},
    );
  }

  @override
  Future<void> deleteTweet(String tweetId) async {
    await _client.delete(ApiEndpoints.tweetById(tweetId));
  }

  @override
  Future<TweetModel> undoDeleteTweet() async {
    final Map<String, dynamic> res = await _client.post(
      ApiEndpoints.undoDeleteTweet,
    );
    return TweetModel.fromJson(
      (res['tweet'] as Map<String, dynamic>?) ?? <String, dynamic>{},
    );
  }

  @override
  Future<TweetModel> toggleLike(TweetModel tweet) async {
    final Map<String, dynamic> res = tweet.isLiked
        ? await _client.delete(ApiEndpoints.tweetLike(tweet.id))
        : await _client.post(ApiEndpoints.tweetLike(tweet.id));
    return TweetModel.fromJson(
      (res['tweet'] as Map<String, dynamic>?) ?? <String, dynamic>{},
    );
  }

  @override
  Future<TweetModel> toggleRepost(TweetModel tweet) async {
    final Map<String, dynamic> res = tweet.isReposted
        ? await _client.delete(ApiEndpoints.tweetRepost(tweet.id))
        : await _client.post(ApiEndpoints.tweetRepost(tweet.id));
    return TweetModel.fromJson(
      (res['tweet'] as Map<String, dynamic>?) ?? <String, dynamic>{},
    );
  }

  @override
  Future<TweetModel> toggleBookmark(TweetModel tweet) async {
    final Map<String, dynamic> res = tweet.isBookmarked
        ? await _client.delete(ApiEndpoints.tweetBookmark(tweet.id))
        : await _client.post(ApiEndpoints.tweetBookmark(tweet.id));
    return TweetModel.fromJson(
      (res['tweet'] as Map<String, dynamic>?) ?? <String, dynamic>{},
    );
  }

  @override
  Future<List<TweetModel>> fetchBookmarks() async {
    final Map<String, dynamic> res = await _client.get(ApiEndpoints.bookmarks);
    final List<dynamic> raw =
        (res['bookmarks'] as List<dynamic>?) ?? <dynamic>[];
    return raw
        .whereType<Map<String, dynamic>>()
        .map(TweetModel.fromJson)
        .toList(growable: false);
  }

  @override
  Future<TweetModel> fetchTweetById(String tweetId) async {
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.tweetById(tweetId),
    );
    return TweetModel.fromJson(
      (res['tweet'] as Map<String, dynamic>?) ?? <String, dynamic>{},
    );
  }

  @override
  Future<List<ReplyNode>> fetchReplies(String tweetId) async {
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.tweetReplies(tweetId),
    );
    final List<dynamic> raw = (res['replies'] as List<dynamic>?) ?? <dynamic>[];
    return raw
        .whereType<Map<String, dynamic>>()
        .map(ReplyNode.fromJson)
        .toList(growable: false);
  }

  @override
  Future<ReplyNode> addReply({
    required String parentTweetId,
    required String body,
  }) async {
    final Map<String, dynamic> res = await _client.post(
      ApiEndpoints.tweetReplies(parentTweetId),
      body: <String, dynamic>{'body': body.trim()},
    );
    return ReplyNode.fromJson(
      (res['reply'] as Map<String, dynamic>?) ?? <String, dynamic>{},
    );
  }
}
