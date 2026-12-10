import 'package:flutter/material.dart';

import '../../core/theme/x_colors.dart';

class XDivider extends StatelessWidget {
  const XDivider({super.key, this.height = 0.6});

  final double height;

  @override
  Widget build(BuildContext context) {
    final bool isDark = Theme.of(context).brightness == Brightness.dark;
    return Container(
      height: height,
      color: isDark ? XColors.darkBorder : XColors.lightDivider,
    );
  }
}
