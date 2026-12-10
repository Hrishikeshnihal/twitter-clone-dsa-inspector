import 'package:flutter/material.dart';

import '../../core/constants/app_strings.dart';
import '../../core/networking/api_exception.dart';
import '../../core/theme/x_colors.dart';
import '../../core/utils/validators.dart';
import '../../models/user_model.dart';
import '../../providers/app_state.dart';
import '../../shared/widgets/x_avatar.dart';
import '../../shared/widgets/x_divider.dart';

class ComposeScreen extends StatefulWidget {
  const ComposeScreen({super.key});

  @override
  State<ComposeScreen> createState() => _ComposeScreenState();
}

class _ComposeScreenState extends State<ComposeScreen> {
  final TextEditingController _controller = TextEditingController();
  bool _submitting = false;
  String? _errorMessage;

  @override
  void dispose() {
    _controller.dispose();
    super.dispose();
  }

  Future<void> _submit() async {
    if (Validators.tweetBody(_controller.text) != null || _submitting) return;
    setState(() {
      _submitting = true;
      _errorMessage = null;
    });
    final AppState state = AppStateScope.of(context);
    try {
      await state.createTweet(body: _controller.text);
      if (mounted) {
        Navigator.of(context).pop();
      }
    } on ApiException catch (e) {
      if (mounted) {
        setState(() {
          _submitting = false;
          _errorMessage = e.message;
        });
      }
    } catch (_) {
      if (mounted) {
        setState(() {
          _submitting = false;
          _errorMessage = 'Failed to publish post. Your draft was preserved.';
        });
      }
    }
  }

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);
    final UserModel? user = state.currentUser;
    final bool isDark = Theme.of(context).brightness == Brightness.dark;
    final Color secondaryText = isDark
        ? XColors.darkTextSecondary
        : XColors.lightTextSecondary;

    final int length = _controller.text.length;
    final int remaining = AppStrings.maxTweetLength - length;
    final bool canPost =
        !_submitting &&
        _controller.text.trim().isNotEmpty &&
        length <= AppStrings.maxTweetLength;

    return Scaffold(
      appBar: AppBar(
        leadingWidth: 84,
        leading: TextButton(
          onPressed: () => Navigator.of(context).pop(),
          child: Text(
            'Cancel',
            style: TextStyle(
              color: isDark
                  ? XColors.darkTextPrimary
                  : XColors.lightTextPrimary,
              fontSize: 15,
            ),
          ),
        ),
        actions: <Widget>[
          Padding(
            padding: const EdgeInsets.only(right: 12),
            child: FilledButton(
              onPressed: canPost ? _submit : null,
              style: FilledButton.styleFrom(
                backgroundColor: XColors.xBlue,
                foregroundColor: Colors.white,
                shape: const StadiumBorder(),
                padding: const EdgeInsets.symmetric(horizontal: 18),
              ),
              child: _submitting
                  ? const SizedBox(
                      width: 16,
                      height: 16,
                      child: CircularProgressIndicator(
                        strokeWidth: 2,
                        color: Colors.white,
                      ),
                    )
                  : const Text(
                      'Post',
                      style: TextStyle(
                        fontWeight: FontWeight.w700,
                        fontSize: 15,
                      ),
                    ),
            ),
          ),
        ],
      ),
      body: Column(
        children: <Widget>[
          if (_errorMessage != null)
            Container(
              width: double.infinity,
              padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 10),
              color: XColors.dangerRed.withValues(alpha: 0.14),
              child: Text(
                _errorMessage!,
                style: const TextStyle(color: XColors.dangerRed, fontSize: 13),
              ),
            ),
          Expanded(
            child: SingleChildScrollView(
              padding: const EdgeInsets.fromLTRB(16, 8, 16, 16),
              child: Row(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: <Widget>[
                  XAvatar(
                    name: user?.displayName ?? 'User',
                    color: user?.avatarColor ?? XColors.xBlue,
                    radius: 20,
                  ),
                  const SizedBox(width: 12),
                  Expanded(
                    child: TextField(
                      controller: _controller,
                      autofocus: true,
                      maxLines: null,
                      minLines: 5,
                      maxLength: AppStrings.maxTweetLength,
                      onChanged: (_) => setState(() {}),
                      style: const TextStyle(fontSize: 18, height: 1.35),
                      decoration: const InputDecoration(
                        hintText: "What's happening?",
                        counterText: '',
                        border: InputBorder.none,
                        enabledBorder: InputBorder.none,
                        focusedBorder: InputBorder.none,
                      ),
                    ),
                  ),
                ],
              ),
            ),
          ),
          const XDivider(),
          SafeArea(
            top: false,
            child: Padding(
              padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 6),
              child: Row(
                children: <Widget>[
                  IconButton(
                    tooltip: 'Media upload unavailable in this phase',
                    icon: Icon(Icons.image_outlined, color: secondaryText),
                    onPressed: () {
                      ScaffoldMessenger.of(context).showSnackBar(
                        const SnackBar(
                          content: Text(
                            'Media upload is not yet supported by the C++ backend.',
                          ),
                        ),
                      );
                    },
                  ),
                  IconButton(
                    tooltip: 'Add hashtag',
                    icon: const Icon(Icons.tag_rounded, color: XColors.xBlue),
                    onPressed: () {
                      final String next = '${_controller.text} #DataStructures'
                          .trimLeft();
                      if (next.length <= AppStrings.maxTweetLength) {
                        _controller.text = next;
                        _controller.selection = TextSelection.collapsed(
                          offset: next.length,
                        );
                        setState(() {});
                      }
                    },
                  ),
                  const Spacer(),
                  SizedBox(
                    width: 24,
                    height: 24,
                    child: CircularProgressIndicator(
                      value: (length / AppStrings.maxTweetLength).clamp(
                        0.0,
                        1.0,
                      ),
                      strokeWidth: 2.5,
                      backgroundColor: isDark
                          ? XColors.darkBorder
                          : XColors.lightDivider,
                      color: remaining <= 20
                          ? (remaining <= 0 ? XColors.dangerRed : Colors.amber)
                          : XColors.xBlue,
                    ),
                  ),
                  const SizedBox(width: 10),
                  Text(
                    '$remaining',
                    style: TextStyle(
                      fontSize: 13,
                      fontWeight: FontWeight.w600,
                      color: remaining <= 20
                          ? XColors.dangerRed
                          : secondaryText,
                    ),
                  ),
                ],
              ),
            ),
          ),
        ],
      ),
    );
  }
}
