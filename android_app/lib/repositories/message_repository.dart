import '../core/constants/api_endpoints.dart';
import '../core/networking/api_client.dart';
import '../models/message_model.dart';

abstract class MessageRepository {
  Future<List<ConversationModel>> fetchConversations();
  Future<ConversationModel> createOrOpenConversation(String peerHandle);
  Future<List<ChatMessageModel>> fetchMessages({
    required String conversationId,
    required String currentUserId,
  });
  Future<ChatMessageModel> sendMessage({
    required String conversationId,
    required String currentUserId,
    required String text,
  });
}

class ApiMessageRepository implements MessageRepository {
  ApiMessageRepository({required this._client});

  final ApiClient _client;

  @override
  Future<List<ConversationModel>> fetchConversations() async {
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.conversations,
    );
    final List<dynamic> raw =
        (res['conversations'] as List<dynamic>?) ?? <dynamic>[];
    return raw
        .whereType<Map<String, dynamic>>()
        .map(ConversationModel.fromJson)
        .toList(growable: false);
  }

  @override
  Future<ConversationModel> createOrOpenConversation(String peerHandle) async {
    final Map<String, dynamic> res = await _client.post(
      ApiEndpoints.conversations,
      body: <String, dynamic>{
        'peer_handle': peerHandle.trim().replaceFirst(RegExp(r'^@'), ''),
      },
    );
    return ConversationModel.fromJson(res);
  }

  @override
  Future<List<ChatMessageModel>> fetchMessages({
    required String conversationId,
    required String currentUserId,
  }) async {
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.conversationMessages(conversationId),
    );
    final List<dynamic> raw =
        (res['messages'] as List<dynamic>?) ?? <dynamic>[];
    return raw
        .whereType<Map<String, dynamic>>()
        .map(
          (Map<String, dynamic> m) =>
              ChatMessageModel.fromJson(m, currentUserId: currentUserId),
        )
        .toList(growable: false);
  }

  @override
  Future<ChatMessageModel> sendMessage({
    required String conversationId,
    required String currentUserId,
    required String text,
  }) async {
    final Map<String, dynamic> res = await _client.post(
      ApiEndpoints.conversationMessages(conversationId),
      body: <String, dynamic>{'body': text.trim()},
    );
    return ChatMessageModel.fromJson(
      (res['message'] as Map<String, dynamic>?) ?? <String, dynamic>{},
      currentUserId: currentUserId,
    );
  }
}
