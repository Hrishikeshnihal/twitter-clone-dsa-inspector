import 'package:flutter/material.dart';

import 'user_model.dart';

enum NotificationType { like, follow, reply, repost }

class NotificationModel {
  const NotificationModel({
    required this.id,
    required this.type,
    required this.actorName,
    required this.actorHandle,
    required this.actorColor,
    required this.createdAt,
    this.targetTweetId,
    this.tweetExcerpt,
    this.isMention = false,
    this.isRead = false,
  });

  final String id;
  final NotificationType type;
  final String actorName;
  final String actorHandle;
  final Color actorColor;
  final DateTime createdAt;
  final String? targetTweetId;
  final String? tweetExcerpt;
  final bool isMention;
  final bool isRead;

  factory NotificationModel.fromJson(Map<String, dynamic> json) {
    final String handle = json['actor_handle'] as String? ?? 'user';
    final int kindIdx = (json['kind'] as num?)?.toInt() ?? 0;
    final NotificationType type = switch (kindIdx) {
      1 => NotificationType.follow,
      2 => NotificationType.reply,
      3 => NotificationType.repost,
      _ => NotificationType.like,
    };
    final int createdMs =
        (json['created_at_ms'] as num?)?.toInt() ??
        DateTime.now().millisecondsSinceEpoch;
    final int tid = (json['target_tweet_id'] as num?)?.toInt() ?? 0;
    final String excerpt = json['excerpt'] as String? ?? '';
    return NotificationModel(
      id: (json['id'] ?? '').toString(),
      type: type,
      actorName: handle,
      actorHandle: handle,
      actorColor: UserModel.colorForHandle(handle),
      createdAt: DateTime.fromMillisecondsSinceEpoch(createdMs),
      targetTweetId: tid > 0 ? tid.toString() : null,
      tweetExcerpt: excerpt.isEmpty ? null : excerpt,
      isMention: json['is_mention'] as bool? ?? false,
      isRead: json['is_read'] as bool? ?? false,
    );
  }

  NotificationModel copyWith({bool? isRead}) {
    return NotificationModel(
      id: id,
      type: type,
      actorName: actorName,
      actorHandle: actorHandle,
      actorColor: actorColor,
      createdAt: createdAt,
      targetTweetId: targetTweetId,
      tweetExcerpt: tweetExcerpt,
      isMention: isMention,
      isRead: isRead ?? this.isRead,
    );
  }
}
