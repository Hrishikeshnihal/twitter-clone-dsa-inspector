import 'package:flutter/material.dart';

import '../core/theme/x_theme.dart';
import '../features/authentication/welcome_screen.dart';
import '../features/splash/splash_screen.dart';
import '../providers/app_state.dart';
import 'app_shell.dart';

class XCloneApp extends StatefulWidget {
  const XCloneApp({super.key, this.skipSplash = false, this.appState});

  final bool skipSplash;
  final AppState? appState;

  @override
  State<XCloneApp> createState() => _XCloneAppState();
}

class _XCloneAppState extends State<XCloneApp> with WidgetsBindingObserver {
  late final AppState _appState;
  late final bool _ownsState;
  late bool _showSplash;

  @override
  void initState() {
    super.initState();
    WidgetsBinding.instance.addObserver(this);
    _ownsState = widget.appState == null;
    _appState = widget.appState ?? AppState();
    _showSplash = !widget.skipSplash;
  }

  @override
  void didChangeAppLifecycleState(AppLifecycleState state) {
    if (state == AppLifecycleState.resumed) {
      _appState.recoverConnection();
    }
  }

  @override
  void dispose() {
    WidgetsBinding.instance.removeObserver(this);
    if (_ownsState) {
      _appState.dispose();
    }
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return AppStateScope(
      state: _appState,
      child: AnimatedBuilder(
        animation: _appState,
        builder: (BuildContext context, _) {
          return MaterialApp(
            title: 'X',
            debugShowCheckedModeBanner: false,
            theme: XTheme.light(),
            darkTheme: XTheme.dark(),
            themeMode: _appState.themeMode,
            home: _showSplash
                ? SplashScreen(
                    onFinished: () {
                      if (mounted) setState(() => _showSplash = false);
                    },
                  )
                : (_appState.isAuthenticated
                      ? const AppShell()
                      : const WelcomeScreen()),
          );
        },
      ),
    );
  }
}
