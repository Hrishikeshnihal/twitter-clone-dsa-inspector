import 'package:flutter/material.dart';

/// Vector-sharp X logo rendered via CustomPainter.
class XLogo extends StatelessWidget {
  const XLogo({super.key, this.size = 24, this.color});

  final double size;
  final Color? color;

  @override
  Widget build(BuildContext context) {
    final Color effectiveColor =
        color ?? Theme.of(context).colorScheme.onSurface;
    return SizedBox(
      width: size,
      height: size,
      child: CustomPaint(painter: _XLogoPainter(effectiveColor)),
    );
  }
}

class _XLogoPainter extends CustomPainter {
  const _XLogoPainter(this.color);

  final Color color;

  @override
  void paint(Canvas canvas, Size size) {
    final double w = size.width;
    final double h = size.height;

    final Paint fill = Paint()
      ..color = color
      ..style = PaintingStyle.fill;

    // Outer X silhouette matching X's double-stroke + single-stroke geometry.
    final Path path1 = Path()
      ..moveTo(w * 0.06, h * 0.08)
      ..lineTo(w * 0.27, h * 0.08)
      ..lineTo(w * 0.94, h * 0.92)
      ..lineTo(w * 0.73, h * 0.92)
      ..close();

    final Path innerCut = Path()
      ..moveTo(w * 0.145, h * 0.13)
      ..lineTo(w * 0.23, h * 0.13)
      ..lineTo(w * 0.855, h * 0.87)
      ..lineTo(w * 0.77, h * 0.87)
      ..close();

    final Path hollowBar = Path.combine(
      PathOperation.difference,
      path1,
      innerCut,
    );
    canvas.drawPath(hollowBar, fill);

    final Paint crossPaint = Paint()
      ..color = color
      ..strokeWidth = w * 0.085
      ..strokeCap = StrokeCap.butt;

    canvas.drawLine(
      Offset(w * 0.88, h * 0.09),
      Offset(w * 0.09, h * 0.91),
      crossPaint,
    );
  }

  @override
  bool shouldRepaint(covariant _XLogoPainter oldDelegate) =>
      oldDelegate.color != color;
}
