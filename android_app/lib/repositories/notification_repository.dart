import '../core/constants/api_endpoints.dart';
import '../core/networking/api_client.dart';
import '../models/notification_model.dart';

abstract class NotificationRepository {
  Future<List<NotificationModel>> fetchNotifications();
  Future<void> markRead(String notificationId);
  Future<void> markAllRead();
}

class ApiNotificationRepository implements NotificationRepository {
  ApiNotificationRepository({required this._client});

  final ApiClient _client;

  @override
  Future<List<NotificationModel>> fetchNotifications() async {
    final Map<String, dynamic> res = await _client.get(
      ApiEndpoints.notifications,
    );
    final List<dynamic> raw =
        (res['notifications'] as List<dynamic>?) ?? <dynamic>[];
    return raw
        .whereType<Map<String, dynamic>>()
        .map(NotificationModel.fromJson)
        .toList(growable: false);
  }

  @override
  Future<void> markRead(String notificationId) async {
    await _client.patch(ApiEndpoints.notificationRead(notificationId));
  }

  @override
  Future<void> markAllRead() async {
    await _client.post(ApiEndpoints.notificationsReadAll);
  }
}
