import 'package:flutter/material.dart';

import 'user_model.dart';

class ChatMessageModel {
  const ChatMessageModel({
    required this.id,
    required this.senderId,
    required this.senderHandle,
    required this.text,
    required this.sentAt,
    required this.isMe,
    this.delivered = true,
  });

  final String id;
  final String senderId;
  final String senderHandle;
  final String text;
  final DateTime sentAt;
  final bool isMe;
  final bool delivered;

  factory ChatMessageModel.fromJson(
    Map<String, dynamic> json, {
    required String currentUserId,
  }) {
    final String sid = (json['sender_id'] ?? '').toString();
    final int sentMs =
        (json['sent_at_ms'] as num?)?.toInt() ??
        DateTime.now().millisecondsSinceEpoch;
    return ChatMessageModel(
      id: (json['id'] ?? '').toString(),
      senderId: sid,
      senderHandle: sid == currentUserId ? 'me' : 'peer',
      text: json['body'] as String? ?? '',
      sentAt: DateTime.fromMillisecondsSinceEpoch(sentMs),
      isMe: sid == currentUserId,
      delivered: json['delivered'] as bool? ?? true,
    );
  }
}

class ConversationModel {
  const ConversationModel({
    required this.id,
    required this.peerName,
    required this.peerHandle,
    required this.peerColor,
    required this.peerVerified,
    required this.messages,
  });

  final String id;
  final String peerName;
  final String peerHandle;
  final Color peerColor;
  final bool peerVerified;
  final List<ChatMessageModel> messages;

  ChatMessageModel? get lastMessage => messages.isEmpty ? null : messages.last;

  factory ConversationModel.fromJson(Map<String, dynamic> json) {
    final Map<String, dynamic> peerJson =
        (json['peer'] as Map<String, dynamic>?) ?? <String, dynamic>{};
    final UserModel peer = UserModel.fromJson(peerJson);
    return ConversationModel(
      id: (json['id'] ?? json['conversation_id'] ?? '').toString(),
      peerName: peer.displayName,
      peerHandle: peer.handle,
      peerColor: peer.avatarColor,
      peerVerified: peer.verified,
      messages: const <ChatMessageModel>[],
    );
  }

  ConversationModel copyWith({List<ChatMessageModel>? messages}) {
    return ConversationModel(
      id: id,
      peerName: peerName,
      peerHandle: peerHandle,
      peerColor: peerColor,
      peerVerified: peerVerified,
      messages: messages ?? this.messages,
    );
  }
}
