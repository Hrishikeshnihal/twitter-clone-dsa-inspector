import 'package:flutter/material.dart';

import '../../core/theme/x_colors.dart';
import '../../core/utils/time_formatter.dart';
import '../../models/notification_model.dart';
import '../../providers/app_state.dart';
import '../../shared/widgets/x_avatar.dart';
import '../../shared/widgets/x_divider.dart';
import '../home/tweet_detail_screen.dart';
import '../profile/profile_screen.dart';

class NotificationsScreen extends StatefulWidget {
  const NotificationsScreen({super.key, required this.onOpenDrawer});

  final VoidCallback onOpenDrawer;

  @override
  State<NotificationsScreen> createState() => _NotificationsScreenState();
}

class _NotificationsScreenState extends State<NotificationsScreen>
    with SingleTickerProviderStateMixin {
  late final TabController _tabController;

  @override
  void initState() {
    super.initState();
    _tabController = TabController(length: 2, vsync: this);
  }

  @override
  void dispose() {
    _tabController.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);
    final List<NotificationModel> all = state.notifications;
    final List<NotificationModel> mentions = all
        .where((NotificationModel n) => n.isMention)
        .toList(growable: false);

    return Scaffold(
      appBar: AppBar(
        leading: IconButton(
          onPressed: widget.onOpenDrawer,
          icon: XAvatar(
            name: state.currentUser?.displayName ?? 'User',
            color: state.currentUser?.avatarColor ?? XColors.xBlue,
            radius: 15,
          ),
        ),
        title: const Text(
          'Notifications',
          style: TextStyle(fontWeight: FontWeight.w700, fontSize: 19),
        ),
        actions: <Widget>[
          if (state.unreadNotificationCount > 0)
            IconButton(
              tooltip: 'Mark all as read',
              icon: const Icon(Icons.done_all_rounded),
              onPressed: state.markAllNotificationsRead,
            ),
        ],
        bottom: PreferredSize(
          preferredSize: const Size.fromHeight(44),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: <Widget>[
              TabBar(
                controller: _tabController,
                indicatorSize: TabBarIndicatorSize.label,
                indicatorWeight: 3,
                labelStyle: const TextStyle(
                  fontWeight: FontWeight.w700,
                  fontSize: 15,
                ),
                tabs: const <Tab>[
                  Tab(text: 'All'),
                  Tab(text: 'Mentions'),
                ],
              ),
              const XDivider(),
            ],
          ),
        ),
      ),
      body: TabBarView(
        controller: _tabController,
        children: <Widget>[
          _NotificationList(items: all),
          _NotificationList(items: mentions),
        ],
      ),
    );
  }
}

class _NotificationList extends StatelessWidget {
  const _NotificationList({required this.items});

  final List<NotificationModel> items;

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);
    final bool isDark = Theme.of(context).brightness == Brightness.dark;
    final Color primaryText = isDark
        ? XColors.darkTextPrimary
        : XColors.lightTextPrimary;
    final Color secondaryText = isDark
        ? XColors.darkTextSecondary
        : XColors.lightTextSecondary;

    if (items.isEmpty) {
      return RefreshIndicator(
        onRefresh: state.loadNotifications,
        child: ListView(
          children: <Widget>[
            const SizedBox(height: 80),
            Center(
              child: Text(
                'Nothing to see here — yet.',
                style: TextStyle(color: secondaryText),
              ),
            ),
          ],
        ),
      );
    }

    return RefreshIndicator(
      color: XColors.xBlue,
      onRefresh: state.loadNotifications,
      child: ListView.separated(
        itemCount: items.length,
        separatorBuilder: (_, _) => const XDivider(),
        itemBuilder: (BuildContext context, int index) {
          final NotificationModel item = items[index];
          final (
            IconData icon,
            Color iconColor,
            String verb,
          ) = switch (item.type) {
            NotificationType.like => (
              Icons.favorite_rounded,
              XColors.likePink,
              'liked your post',
            ),
            NotificationType.follow => (
              Icons.person_rounded,
              XColors.xBlue,
              'followed you',
            ),
            NotificationType.reply => (
              Icons.chat_bubble_rounded,
              XColors.xBlue,
              'replied to you',
            ),
            NotificationType.repost => (
              Icons.repeat_rounded,
              XColors.repostGreen,
              'reposted your post',
            ),
          };

          return InkWell(
            onTap: () async {
              if (!item.isRead) {
                await state.markNotificationRead(item.id);
              }
              if (!context.mounted) return;
              if (item.targetTweetId != null) {
                Navigator.of(context).push(
                  MaterialPageRoute<void>(
                    builder: (_) =>
                        TweetDetailScreen(tweetId: item.targetTweetId!),
                  ),
                );
              } else {
                Navigator.of(context).push(
                  MaterialPageRoute<void>(
                    builder: (_) => ProfileScreen(handle: item.actorHandle),
                  ),
                );
              }
            },
            child: Container(
              color: item.isRead
                  ? Colors.transparent
                  : XColors.xBlue.withValues(alpha: 0.06),
              padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 12),
              child: Row(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: <Widget>[
                  SizedBox(
                    width: 34,
                    child: Align(
                      alignment: Alignment.topRight,
                      child: Icon(icon, size: 22, color: iconColor),
                    ),
                  ),
                  const SizedBox(width: 12),
                  Expanded(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: <Widget>[
                        XAvatar(
                          name: item.actorName,
                          color: item.actorColor,
                          radius: 16,
                        ),
                        const SizedBox(height: 6),
                        RichText(
                          text: TextSpan(
                            style: TextStyle(fontSize: 15, color: primaryText),
                            children: <InlineSpan>[
                              TextSpan(
                                text: '@${item.actorHandle}',
                                style: const TextStyle(
                                  fontWeight: FontWeight.w700,
                                ),
                              ),
                              TextSpan(
                                text:
                                    ' $verb · ${TimeFormatter.relativeShort(item.createdAt)}',
                              ),
                            ],
                          ),
                        ),
                        if (item.tweetExcerpt != null) ...<Widget>[
                          const SizedBox(height: 4),
                          Text(
                            item.tweetExcerpt!,
                            style: TextStyle(
                              fontSize: 14,
                              color: secondaryText,
                            ),
                          ),
                        ],
                      ],
                    ),
                  ),
                ],
              ),
            ),
          );
        },
      ),
    );
  }
}
