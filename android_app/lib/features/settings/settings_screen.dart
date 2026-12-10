import 'package:flutter/material.dart';

import '../../core/theme/x_colors.dart';
import '../../providers/app_state.dart';
import '../../services/ws_service.dart';
import '../../shared/widgets/x_divider.dart';
import 'server_setup_screen.dart';

class SettingsScreen extends StatelessWidget {
  const SettingsScreen({super.key});

  Future<void> _editServerUrl(BuildContext context) async {
    await Navigator.of(
      context,
    ).push(MaterialPageRoute<void>(builder: (_) => const ServerSetupScreen()));
  }

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);
    final bool isDark = Theme.of(context).brightness == Brightness.dark;
    final Color secondaryText = isDark
        ? XColors.darkTextSecondary
        : XColors.lightTextSecondary;

    return Scaffold(
      appBar: AppBar(
        title: const Text(
          'Settings and privacy',
          style: TextStyle(fontWeight: FontWeight.w700, fontSize: 19),
        ),
        bottom: const PreferredSize(
          preferredSize: Size.fromHeight(1),
          child: XDivider(),
        ),
      ),
      body: ListView(
        children: <Widget>[
          SwitchListTile(
            title: const Text(
              'Pure Black OLED Dark Theme',
              style: TextStyle(fontWeight: FontWeight.w600),
            ),
            subtitle: Text(
              state.themeMode == ThemeMode.dark
                  ? 'Enabled (#000000)'
                  : 'Light theme (#FFFFFF)',
              style: TextStyle(color: secondaryText),
            ),
            value: state.themeMode == ThemeMode.dark,
            activeThumbColor: XColors.xBlue,
            onChanged: (_) => state.toggleTheme(),
          ),
          const XDivider(),
          ListTile(
            leading: const Icon(Icons.dns_outlined),
            title: const Text('C++ Crow Backend URL'),
            subtitle: Text(
              state.serverBaseUrl,
              style: TextStyle(color: secondaryText, fontSize: 13),
            ),
            trailing: const Icon(Icons.edit_outlined, size: 18),
            onTap: () => _editServerUrl(context),
          ),
          const XDivider(),
          ValueListenableBuilder<WsConnectionStatus>(
            valueListenable: state.wsStatus,
            builder: (BuildContext context, WsConnectionStatus ws, _) {
              final String label = switch (ws) {
                WsConnectionStatus.connected => 'Connected (/ws/v1/stream)',
                WsConnectionStatus.connecting => 'Connecting...',
                WsConnectionStatus.disconnected => 'Disconnected',
              };
              return ListTile(
                leading: Icon(
                  Icons.bolt_rounded,
                  color: ws == WsConnectionStatus.connected
                      ? XColors.repostGreen
                      : secondaryText,
                ),
                title: const Text('Real-Time WebSocket'),
                subtitle: Text(
                  label,
                  style: TextStyle(color: secondaryText, fontSize: 13),
                ),
              );
            },
          ),
          const XDivider(),
          ListTile(
            leading: const Icon(Icons.logout_rounded, color: XColors.dangerRed),
            title: const Text(
              'Sign out',
              style: TextStyle(
                color: XColors.dangerRed,
                fontWeight: FontWeight.w600,
              ),
            ),
            onTap: () async {
              await state.signOut();
              if (context.mounted) {
                Navigator.of(context).popUntil((Route<dynamic> r) => r.isFirst);
              }
            },
          ),
        ],
      ),
    );
  }
}
