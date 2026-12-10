import 'package:flutter/material.dart';

import '../../core/theme/x_colors.dart';
import '../../providers/app_state.dart';
import '../../shared/widgets/x_logo.dart';

class SplashScreen extends StatefulWidget {
  const SplashScreen({super.key, required this.onFinished});

  final VoidCallback onFinished;

  @override
  State<SplashScreen> createState() => _SplashScreenState();
}

class _SplashScreenState extends State<SplashScreen>
    with SingleTickerProviderStateMixin {
  late final AnimationController _controller;
  late final Animation<double> _scaleAnimation;

  @override
  void initState() {
    super.initState();
    _controller = AnimationController(
      vsync: this,
      duration: const Duration(milliseconds: 550),
    );
    _scaleAnimation = Tween<double>(
      begin: 0.85,
      end: 1.0,
    ).animate(CurvedAnimation(parent: _controller, curve: Curves.easeOutCubic));
    _controller.forward();
    WidgetsBinding.instance.addPostFrameCallback((_) => _bootstrap());
  }

  Future<void> _bootstrap() async {
    final AppState state = AppStateScope.of(context);
    await Future.wait(<Future<void>>[
      state.restoreSession(),
      Future<void>.delayed(const Duration(milliseconds: 750)),
    ]);
    if (!mounted) return;
    widget.onFinished();
  }

  @override
  void dispose() {
    _controller.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      backgroundColor: XColors.darkBackground,
      body: Center(
        child: ScaleTransition(
          scale: _scaleAnimation,
          child: const XLogo(size: 64, color: Colors.white),
        ),
      ),
    );
  }
}
