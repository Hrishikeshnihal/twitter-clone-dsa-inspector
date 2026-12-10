abstract final class TimeFormatter {
  static String relativeShort(DateTime timestamp, {DateTime? now}) {
    final DateTime ref = now ?? DateTime.now();
    final Duration diff = ref.difference(timestamp);
    if (diff.inSeconds < 5) return 'now';
    if (diff.inSeconds < 60) return '${diff.inSeconds}s';
    if (diff.inMinutes < 60) return '${diff.inMinutes}m';
    if (diff.inHours < 24) return '${diff.inHours}h';
    if (diff.inDays < 7) return '${diff.inDays}d';
    const List<String> months = <String>[
      'Jan',
      'Feb',
      'Mar',
      'Apr',
      'May',
      'Jun',
      'Jul',
      'Aug',
      'Sep',
      'Oct',
      'Nov',
      'Dec',
    ];
    return '${months[timestamp.month - 1]} ${timestamp.day}';
  }

  static String compactCount(int count) {
    if (count < 1000) return count == 0 ? '' : '$count';
    if (count < 1000000) {
      final double k = count / 1000.0;
      return k >= 10 ? '${k.toStringAsFixed(0)}K' : '${k.toStringAsFixed(1)}K';
    }
    final double m = count / 1000000.0;
    return '${m.toStringAsFixed(1)}M';
  }
}
