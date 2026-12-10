import 'package:flutter/material.dart';

import '../../core/constants/app_strings.dart';
import '../../core/theme/x_colors.dart';
import '../../providers/app_state.dart';
import '../../shared/widgets/x_logo.dart';
import '../settings/server_setup_screen.dart';
import 'create_account_screen.dart';
import 'sign_in_screen.dart';

class WelcomeScreen extends StatelessWidget {
  const WelcomeScreen({super.key});

  Future<void> _openServerDialog(BuildContext context) async {
    await Navigator.of(
      context,
    ).push(MaterialPageRoute<void>(builder: (_) => const ServerSetupScreen()));
  }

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
    final Color borderColor = isDark
        ? XColors.darkBorder
        : XColors.lightDivider;

    return Scaffold(
      body: SafeArea(
        child: Padding(
          padding: const EdgeInsets.symmetric(horizontal: 28, vertical: 16),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: <Widget>[
              Stack(
                alignment: Alignment.center,
                children: <Widget>[
                  const XLogo(size: 32),
                  Align(
                    alignment: Alignment.centerRight,
                    child: IconButton(
                      tooltip: 'Backend Server URL',
                      icon: Icon(
                        Icons.dns_outlined,
                        color: secondaryText,
                        size: 20,
                      ),
                      onPressed: () => _openServerDialog(context),
                    ),
                  ),
                ],
              ),
              const Spacer(),
              Text(
                AppStrings.welcomeHeadline,
                style: TextStyle(
                  fontSize: 30,
                  fontWeight: FontWeight.w800,
                  height: 1.15,
                  letterSpacing: -0.5,
                  color: primaryText,
                ),
              ),
              const SizedBox(height: 18),
              Container(
                padding: const EdgeInsets.symmetric(
                  horizontal: 12,
                  vertical: 10,
                ),
                decoration: BoxDecoration(
                  color: isDark ? XColors.darkSurface : XColors.lightSurface,
                  borderRadius: BorderRadius.circular(8),
                  border: Border.all(color: borderColor),
                ),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    Text(
                      AppStrings.educationalNotice,
                      style: TextStyle(
                        fontSize: 12.5,
                        color: secondaryText,
                        height: 1.35,
                      ),
                    ),
                    const SizedBox(height: 6),
                    Text(
                      'Server: ${state.serverBaseUrl}',
                      style: const TextStyle(
                        fontSize: 11.5,
                        fontFamily: 'monospace',
                        color: XColors.xBlue,
                      ),
                    ),
                  ],
                ),
              ),
              if (state.authError != null) ...<Widget>[
                const SizedBox(height: 12),
                Text(
                  state.authError!,
                  style: const TextStyle(
                    color: XColors.dangerRed,
                    fontSize: 13,
                  ),
                ),
              ],
              const Spacer(),
              FilledButton(
                onPressed: state.authLoading
                    ? null
                    : () {
                        state.clearAuthError();
                        Navigator.of(context).push(
                          MaterialPageRoute<void>(
                            builder: (_) => const CreateAccountScreen(),
                          ),
                        );
                      },
                style: FilledButton.styleFrom(
                  backgroundColor: XColors.xBlue,
                  foregroundColor: Colors.white,
                  minimumSize: const Size.fromHeight(48),
                  shape: const StadiumBorder(),
                ),
                child: const Text(
                  AppStrings.createAccount,
                  style: TextStyle(fontWeight: FontWeight.w700, fontSize: 16),
                ),
              ),
              const SizedBox(height: 12),
              OutlinedButton(
                onPressed: state.authLoading
                    ? null
                    : () {
                        state.clearAuthError();
                        Navigator.of(context).push(
                          MaterialPageRoute<void>(
                            builder: (_) => const SignInScreen(),
                          ),
                        );
                      },
                style: OutlinedButton.styleFrom(
                  foregroundColor: XColors.xBlue,
                  side: BorderSide(color: borderColor),
                  minimumSize: const Size.fromHeight(48),
                  shape: const StadiumBorder(),
                ),
                child: const Text(
                  AppStrings.signIn,
                  style: TextStyle(fontWeight: FontWeight.w700, fontSize: 16),
                ),
              ),
              const SizedBox(height: 10),
              TextButton(
                onPressed: () async {
                  await AppStateScope.of(context).enterOfflineMode();
                },
                style: TextButton.styleFrom(
                  foregroundColor: secondaryText,
                  minimumSize: const Size.fromHeight(44),
                  shape: const StadiumBorder(),
                ),
                child: const Text(
                  'Continue in Offline Mode (Local Preview)',
                  style: TextStyle(fontWeight: FontWeight.w600, fontSize: 14),
                ),
              ),
              const SizedBox(height: 8),
            ],
          ),
        ),
      ),
    );
  }
}
