import 'package:flutter/material.dart';

class XAvatar extends StatelessWidget {
  const XAvatar({
    super.key,
    required this.name,
    required this.color,
    this.radius = 20,
    this.borderColor,
    this.borderWidth = 0,
  });

  final String name;
  final Color color;
  final double radius;
  final Color? borderColor;
  final double borderWidth;

  String _initials() {
    final List<String> parts = name
        .trim()
        .split(RegExp(r'\s+'))
        .where((String s) => s.isNotEmpty)
        .toList();
    if (parts.isEmpty) return 'X';
    return parts.take(2).map((String p) => p[0].toUpperCase()).join();
  }

  @override
  Widget build(BuildContext context) {
    final Widget circle = CircleAvatar(
      radius: radius,
      backgroundColor: color,
      child: Text(
        _initials(),
        style: TextStyle(
          color: Colors.white,
          fontWeight: FontWeight.w700,
          fontSize: radius * 0.72,
        ),
      ),
    );

    if (borderWidth <= 0 || borderColor == null) return circle;
    return Container(
      padding: EdgeInsets.all(borderWidth),
      decoration: BoxDecoration(color: borderColor, shape: BoxShape.circle),
      child: circle,
    );
  }
}
