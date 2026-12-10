import 'package:flutter/material.dart';

import '../core/theme/x_colors.dart';
import '../features/bookmarks/bookmarks_screen.dart';
import '../features/compose/compose_screen.dart';
import '../features/explore/explore_screen.dart';
import '../features/home/home_screen.dart';
import '../features/messages/messages_screen.dart';
import '../features/notifications/notifications_screen.dart';
import '../features/profile/profile_screen.dart';
import '../features/settings/server_setup_screen.dart';
import '../features/settings/settings_screen.dart';
import '../models/user_model.dart';
import '../providers/app_state.dart';
import '../shared/widgets/x_avatar.dart';
import '../shared/widgets/x_divider.dart';

class AppShell extends StatefulWidget {
  const AppShell({super.key});

  @override
  State<AppShell> createState() => _AppShellState();
}

class _AppShellState extends State<AppShell> {
  final GlobalKey<ScaffoldState> _scaffoldKey = GlobalKey<ScaffoldState>();
  int _selectedIndex = 0;

  void _openDrawer() {
    _scaffoldKey.currentState?.openDrawer();
  }

  void _openCompose() {
    Navigator.of(context).push(
      MaterialPageRoute<void>(
        fullscreenDialog: true,
        builder: (_) => const ComposeScreen(),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final List<Widget> pages = <Widget>[
      HomeScreen(onOpenDrawer: _openDrawer),
      ExploreScreen(onOpenDrawer: _openDrawer),
      NotificationsScreen(onOpenDrawer: _openDrawer),
      MessagesScreen(onOpenDrawer: _openDrawer),
    ];

    final AppState state = AppStateScope.of(context);
    return Scaffold(
      key: _scaffoldKey,
      drawer: const _XNavigationDrawer(),
      body: Column(
        children: <Widget>[
          if (state.isOfflineMode)
            Material(
              color: const Color(0xFF1D9BF0).withValues(alpha: 0.14),
              child: InkWell(
                onTap: () {
                  Navigator.of(context).push(
                    MaterialPageRoute<void>(
                      builder: (_) => const ServerSetupScreen(),
                    ),
                  );
                },
                child: SafeArea(
                  bottom: false,
                  child: Container(
                    width: double.infinity,
                    padding: const EdgeInsets.symmetric(
                      horizontal: 14,
                      vertical: 6,
                    ),
                    decoration: const BoxDecoration(
                      border: Border(
                        bottom: BorderSide(color: Color(0x331D9BF0)),
                      ),
                    ),
                    child: const Row(
                      children: <Widget>[
                        Icon(
                          Icons.cloud_off_rounded,
                          size: 15,
                          color: XColors.xBlue,
                        ),
                        SizedBox(width: 8),
                        Expanded(
                          child: Text(
                            'OFFLINE LOCAL PREVIEW · Tap to connect to server',
                            style: TextStyle(
                              fontSize: 12,
                              fontWeight: FontWeight.w600,
                              color: XColors.xBlue,
                            ),
                            overflow: TextOverflow.ellipsis,
                          ),
                        ),
                      ],
                    ),
                  ),
                ),
              ),
            ),
          Expanded(
            child: IndexedStack(index: _selectedIndex, children: pages),
          ),
        ],
      ),
      floatingActionButton: _selectedIndex == 3
          ? null
          : FloatingActionButton(
              onPressed: _openCompose,
              tooltip: 'New post',
              child: const Icon(Icons.add, size: 28),
            ),
      bottomNavigationBar: Column(
        mainAxisSize: MainAxisSize.min,
        children: <Widget>[
          const XDivider(),
          BottomNavigationBar(
            currentIndex: _selectedIndex,
            onTap: (int idx) => setState(() => _selectedIndex = idx),
            items: <BottomNavigationBarItem>[
              const BottomNavigationBarItem(
                icon: Icon(Icons.home_outlined, size: 26),
                activeIcon: Icon(Icons.home_rounded, size: 26),
                label: 'Home',
              ),
              const BottomNavigationBarItem(
                icon: Icon(Icons.search_rounded, size: 26),
                activeIcon: Icon(Icons.search_rounded, size: 28),
                label: 'Explore',
              ),
              BottomNavigationBarItem(
                icon: Badge(
                  isLabelVisible:
                      AppStateScope.of(context).unreadNotificationCount > 0,
                  label: Text(
                    '${AppStateScope.of(context).unreadNotificationCount}',
                  ),
                  child: const Icon(Icons.notifications_none_rounded, size: 26),
                ),
                activeIcon: Badge(
                  isLabelVisible:
                      AppStateScope.of(context).unreadNotificationCount > 0,
                  label: Text(
                    '${AppStateScope.of(context).unreadNotificationCount}',
                  ),
                  child: const Icon(Icons.notifications_rounded, size: 26),
                ),
                label: 'Notifications',
              ),
              const BottomNavigationBarItem(
                icon: Icon(Icons.mail_outline_rounded, size: 25),
                activeIcon: Icon(Icons.mail_rounded, size: 25),
                label: 'Messages',
              ),
            ],
          ),
        ],
      ),
    );
  }
}

class _XNavigationDrawer extends StatelessWidget {
  const _XNavigationDrawer();

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);
    final UserModel? user = state.currentUser;
    final bool isDark = Theme.of(context).brightness == Brightness.dark;
    final Color primaryText = isDark
        ? XColors.darkTextPrimary
        : XColors.lightTextPrimary;
    final Color secondaryText = isDark
        ? XColors.darkTextSecondary
        : XColors.lightTextSecondary;

    return Drawer(
      backgroundColor: Theme.of(context).scaffoldBackgroundColor,
      child: SafeArea(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: <Widget>[
            Padding(
              padding: const EdgeInsets.fromLTRB(20, 16, 20, 16),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: <Widget>[
                  XAvatar(
                    name: user?.displayName ?? 'Ada Lovelace',
                    color: user?.avatarColor ?? XColors.xBlue,
                    radius: 22,
                  ),
                  const SizedBox(height: 10),
                  Row(
                    children: <Widget>[
                      Text(
                        user?.displayName ?? 'Ada Lovelace',
                        style: TextStyle(
                          fontWeight: FontWeight.w800,
                          fontSize: 17,
                          color: primaryText,
                        ),
                      ),
                      if (user?.verified ?? false) ...<Widget>[
                        const SizedBox(width: 4),
                        const Icon(
                          Icons.verified,
                          size: 16,
                          color: XColors.verifiedBlue,
                        ),
                      ],
                    ],
                  ),
                  Text(
                    '@${user?.handle ?? 'ada_lovelace'}',
                    style: TextStyle(fontSize: 14, color: secondaryText),
                  ),
                  const SizedBox(height: 12),
                  Row(
                    children: <Widget>[
                      Text(
                        '${user?.followingCount ?? 0}',
                        style: TextStyle(
                          fontWeight: FontWeight.w700,
                          color: primaryText,
                        ),
                      ),
                      Text(
                        ' Following   ',
                        style: TextStyle(color: secondaryText),
                      ),
                      Text(
                        '${user?.followersCount ?? 0}',
                        style: TextStyle(
                          fontWeight: FontWeight.w700,
                          color: primaryText,
                        ),
                      ),
                      Text(
                        ' Followers',
                        style: TextStyle(color: secondaryText),
                      ),
                    ],
                  ),
                ],
              ),
            ),
            const XDivider(),
            ListTile(
              leading: Icon(Icons.person_outline_rounded, color: primaryText),
              title: Text(
                'Profile',
                style: TextStyle(
                  fontWeight: FontWeight.w700,
                  fontSize: 17,
                  color: primaryText,
                ),
              ),
              onTap: () {
                Navigator.of(context).pop();
                Navigator.of(context).push(
                  MaterialPageRoute<void>(
                    builder: (_) =>
                        ProfileScreen(handle: user?.handle ?? 'ada_lovelace'),
                  ),
                );
              },
            ),
            ListTile(
              leading: Icon(Icons.bookmark_border_rounded, color: primaryText),
              title: Text(
                'Bookmarks',
                style: TextStyle(
                  fontWeight: FontWeight.w700,
                  fontSize: 17,
                  color: primaryText,
                ),
              ),
              onTap: () {
                Navigator.of(context).pop();
                Navigator.of(context).push(
                  MaterialPageRoute<void>(
                    builder: (_) => const BookmarksScreen(),
                  ),
                );
              },
            ),
            ListTile(
              leading: Icon(Icons.list_alt_rounded, color: secondaryText),
              title: Text(
                'Lists',
                style: TextStyle(
                  fontWeight: FontWeight.w700,
                  fontSize: 17,
                  color: primaryText,
                ),
              ),
              subtitle: Text(
                'Planned for C++ backend phase',
                style: TextStyle(fontSize: 12, color: secondaryText),
              ),
              onTap: () {
                Navigator.of(context).pop();
                ScaffoldMessenger.of(context).showSnackBar(
                  const SnackBar(
                    content: Text(
                      'Lists will be wired in the C++ backend phase.',
                    ),
                  ),
                );
              },
            ),
            ListTile(
              leading: Icon(Icons.settings_outlined, color: primaryText),
              title: Text(
                'Settings and privacy',
                style: TextStyle(
                  fontWeight: FontWeight.w700,
                  fontSize: 17,
                  color: primaryText,
                ),
              ),
              onTap: () {
                Navigator.of(context).pop();
                Navigator.of(context).push(
                  MaterialPageRoute<void>(
                    builder: (_) => const SettingsScreen(),
                  ),
                );
              },
            ),
            const Spacer(),
            const XDivider(),
            Padding(
              padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 8),
              child: Row(
                mainAxisAlignment: MainAxisAlignment.spaceBetween,
                children: <Widget>[
                  IconButton(
                    tooltip: isDark
                        ? 'Switch to Light theme'
                        : 'Switch to Pure Black OLED Dark',
                    icon: Icon(
                      isDark
                          ? Icons.light_mode_outlined
                          : Icons.dark_mode_outlined,
                      color: primaryText,
                    ),
                    onPressed: state.toggleTheme,
                  ),
                  Text(
                    isDark ? 'OLED Dark' : 'Light',
                    style: TextStyle(fontSize: 12.5, color: secondaryText),
                  ),
                ],
              ),
            ),
          ],
        ),
      ),
    );
  }
}
