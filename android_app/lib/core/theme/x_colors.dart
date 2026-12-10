import 'package:flutter/material.dart';

/// Authentic Twitter/X color palette for Pure Black OLED Dark and Light themes.
abstract final class XColors {
  static const Color xBlue = Color(0xFF1D9BF0);
  static const Color xBluePressed = Color(0xFF1A8CD8);
  static const Color likePink = Color(0xFFF91880);
  static const Color repostGreen = Color(0xFF00BA7C);
  static const Color verifiedBlue = Color(0xFF1D9BF0);
  static const Color dangerRed = Color(0xFFF4212E);

  // OLED Dark
  static const Color darkBackground = Color(0xFF000000);
  static const Color darkSurface = Color(0xFF16181C);
  static const Color darkBorder = Color(0xFF2F3336);
  static const Color darkTextPrimary = Color(0xFFE7E9EA);
  static const Color darkTextSecondary = Color(0xFF71767B);

  // Light
  static const Color lightBackground = Color(0xFFFFFFFF);
  static const Color lightSurface = Color(0xFFEFF3F4);
  static const Color lightBorder = Color(0xFFEFF3F4);
  static const Color lightDivider = Color(0xFFD6DCE0);
  static const Color lightTextPrimary = Color(0xFF0F1419);
  static const Color lightTextSecondary = Color(0xFF536471);
}
