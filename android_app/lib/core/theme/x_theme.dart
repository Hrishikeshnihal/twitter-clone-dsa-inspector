import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import 'x_colors.dart';

abstract final class XTheme {
  static ThemeData dark() {
    const ColorScheme scheme = ColorScheme.dark(
      primary: XColors.xBlue,
      onPrimary: Colors.white,
      secondary: XColors.xBlue,
      surface: XColors.darkBackground,
      onSurface: XColors.darkTextPrimary,
      error: XColors.dangerRed,
    );

    return ThemeData(
      useMaterial3: true,
      brightness: Brightness.dark,
      colorScheme: scheme,
      scaffoldBackgroundColor: XColors.darkBackground,
      canvasColor: XColors.darkBackground,
      dividerColor: XColors.darkBorder,
      splashColor: Colors.white10,
      highlightColor: Colors.white10,
      appBarTheme: const AppBarTheme(
        backgroundColor: XColors.darkBackground,
        foregroundColor: XColors.darkTextPrimary,
        elevation: 0,
        scrolledUnderElevation: 0,
        systemOverlayStyle: SystemUiOverlayStyle(
          statusBarColor: Colors.transparent,
          statusBarIconBrightness: Brightness.light,
          systemNavigationBarColor: Colors.transparent,
          systemNavigationBarIconBrightness: Brightness.light,
        ),
      ),
      bottomNavigationBarTheme: const BottomNavigationBarThemeData(
        backgroundColor: XColors.darkBackground,
        selectedItemColor: XColors.darkTextPrimary,
        unselectedItemColor: XColors.darkTextSecondary,
        type: BottomNavigationBarType.fixed,
        showSelectedLabels: false,
        showUnselectedLabels: false,
        elevation: 0,
      ),
      floatingActionButtonTheme: const FloatingActionButtonThemeData(
        backgroundColor: XColors.xBlue,
        foregroundColor: Colors.white,
        shape: CircleBorder(),
        elevation: 2,
      ),
      tabBarTheme: const TabBarThemeData(
        labelColor: XColors.darkTextPrimary,
        unselectedLabelColor: XColors.darkTextSecondary,
        indicatorColor: XColors.xBlue,
        dividerColor: XColors.darkBorder,
      ),
      inputDecorationTheme: InputDecorationTheme(
        filled: false,
        hintStyle: const TextStyle(color: XColors.darkTextSecondary),
        labelStyle: const TextStyle(color: XColors.darkTextSecondary),
        enabledBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(4),
          borderSide: const BorderSide(color: XColors.darkBorder),
        ),
        focusedBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(4),
          borderSide: const BorderSide(color: XColors.xBlue, width: 1.5),
        ),
        errorBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(4),
          borderSide: const BorderSide(color: XColors.dangerRed),
        ),
        focusedErrorBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(4),
          borderSide: const BorderSide(color: XColors.dangerRed, width: 1.5),
        ),
      ),
    );
  }

  static ThemeData light() {
    const ColorScheme scheme = ColorScheme.light(
      primary: XColors.xBlue,
      onPrimary: Colors.white,
      secondary: XColors.xBlue,
      surface: XColors.lightBackground,
      onSurface: XColors.lightTextPrimary,
      error: XColors.dangerRed,
    );

    return ThemeData(
      useMaterial3: true,
      brightness: Brightness.light,
      colorScheme: scheme,
      scaffoldBackgroundColor: XColors.lightBackground,
      canvasColor: XColors.lightBackground,
      dividerColor: XColors.lightDivider,
      splashColor: Colors.black12,
      highlightColor: Colors.black12,
      appBarTheme: const AppBarTheme(
        backgroundColor: XColors.lightBackground,
        foregroundColor: XColors.lightTextPrimary,
        elevation: 0,
        scrolledUnderElevation: 0,
        systemOverlayStyle: SystemUiOverlayStyle(
          statusBarColor: Colors.transparent,
          statusBarIconBrightness: Brightness.dark,
          systemNavigationBarColor: Colors.transparent,
          systemNavigationBarIconBrightness: Brightness.dark,
        ),
      ),
      bottomNavigationBarTheme: const BottomNavigationBarThemeData(
        backgroundColor: XColors.lightBackground,
        selectedItemColor: XColors.lightTextPrimary,
        unselectedItemColor: XColors.lightTextSecondary,
        type: BottomNavigationBarType.fixed,
        showSelectedLabels: false,
        showUnselectedLabels: false,
        elevation: 0,
      ),
      floatingActionButtonTheme: const FloatingActionButtonThemeData(
        backgroundColor: XColors.xBlue,
        foregroundColor: Colors.white,
        shape: CircleBorder(),
        elevation: 2,
      ),
      tabBarTheme: const TabBarThemeData(
        labelColor: XColors.lightTextPrimary,
        unselectedLabelColor: XColors.lightTextSecondary,
        indicatorColor: XColors.xBlue,
        dividerColor: XColors.lightDivider,
      ),
      inputDecorationTheme: InputDecorationTheme(
        filled: false,
        hintStyle: const TextStyle(color: XColors.lightTextSecondary),
        labelStyle: const TextStyle(color: XColors.lightTextSecondary),
        enabledBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(4),
          borderSide: const BorderSide(color: XColors.lightDivider),
        ),
        focusedBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(4),
          borderSide: const BorderSide(color: XColors.xBlue, width: 1.5),
        ),
        errorBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(4),
          borderSide: const BorderSide(color: XColors.dangerRed),
        ),
        focusedErrorBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(4),
          borderSide: const BorderSide(color: XColors.dangerRed, width: 1.5),
        ),
      ),
    );
  }
}
