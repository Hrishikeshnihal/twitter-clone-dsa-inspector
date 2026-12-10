import 'package:flutter/material.dart';

import 'user_model.dart';

class TweetModel {
  const TweetModel({
    required this.id,
    required this.authorId,
    required this.authorName,
    required this.authorHandle,
    required this.authorAvatarColor,
    required this.body,
    required this.createdAt,
    this.authorVerified = false,
    this.mediaLabel,
    this.mediaAccent,
    this.replyCount = 0,
    this.repostCount = 0,
    this.likeCount = 0,
    this.viewCount = 1,
    this.isLiked = false,
    this.isReposted = false,
    this.isBookmarked = false,
    this.isReply = false,
    this.parentTweetId,
  });

  final String id;
  final String authorId;
  final String authorName;
  final String authorHandle;
  final Color authorAvatarColor;
  final bool authorVerified;
  final String body;
  final DateTime createdAt;
  final String? mediaLabel;
  final Color? mediaAccent;
  final int replyCount;
  final int repostCount;
  final int likeCount;
  final int viewCount;
  final bool isLiked;
  final bool isReposted;
  final bool isBookmarked;
  final bool isReply;
  final String? parentTweetId;

  factory TweetModel.fromJson(Map<String, dynamic> json) {
    final String handle = json['author_handle'] as String? ?? 'user';
    final String rawMedia = json['media_label'] as String? ?? '';
    final int createdMs =
        (json['created_at_ms'] as num?)?.toInt() ??
        DateTime.now().millisecondsSinceEpoch;
    return TweetModel(
      id: (json['id'] ?? '').toString(),
      authorId: (json['author_id'] ?? '').toString(),
      authorName: json['author_name'] as String? ?? handle,
      authorHandle: handle,
      authorAvatarColor: UserModel.colorForHandle(handle),
      authorVerified: json['author_verified'] as bool? ?? false,
      body: json['body'] as String? ?? '',
      createdAt: DateTime.fromMillisecondsSinceEpoch(createdMs),
      mediaLabel: rawMedia.isEmpty ? null : rawMedia,
      mediaAccent: rawMedia.isEmpty ? null : const Color(0xFF1D9BF0),
      replyCount: (json['reply_count'] as num?)?.toInt() ?? 0,
      repostCount: (json['repost_count'] as num?)?.toInt() ?? 0,
      likeCount: (json['like_count'] as num?)?.toInt() ?? 0,
      viewCount: (json['view_count'] as num?)?.toInt() ?? 1,
      isLiked: json['is_liked'] as bool? ?? false,
      isReposted: json['is_reposted'] as bool? ?? false,
      isBookmarked: json['is_bookmarked'] as bool? ?? false,
    );
  }

  TweetModel copyWith({
    int? replyCount,
    int? repostCount,
    int? likeCount,
    int? viewCount,
    bool? isLiked,
    bool? isReposted,
    bool? isBookmarked,
  }) {
    return TweetModel(
      id: id,
      authorId: authorId,
      authorName: authorName,
      authorHandle: authorHandle,
      authorAvatarColor: authorAvatarColor,
      authorVerified: authorVerified,
      body: body,
      createdAt: createdAt,
      mediaLabel: mediaLabel,
      mediaAccent: mediaAccent,
      replyCount: replyCount ?? this.replyCount,
      repostCount: repostCount ?? this.repostCount,
      likeCount: likeCount ?? this.likeCount,
      viewCount: viewCount ?? this.viewCount,
      isLiked: isLiked ?? this.isLiked,
      isReposted: isReposted ?? this.isReposted,
      isBookmarked: isBookmarked ?? this.isBookmarked,
      isReply: isReply,
      parentTweetId: parentTweetId,
    );
  }
}
