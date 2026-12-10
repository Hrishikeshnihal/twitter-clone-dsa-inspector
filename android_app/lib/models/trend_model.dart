class TrendModel {
  const TrendModel({
    required this.id,
    required this.category,
    required this.topic,
    required this.postCountLabel,
  });

  final String id;
  final String category;
  final String topic;
  final String postCountLabel;

  factory TrendModel.fromJson(Map<String, dynamic> json) {
    final String tag = json['tag'] as String? ?? 'trending';
    final int count = (json['count'] as num?)?.toInt() ?? 0;
    return TrendModel(
      id: 'trend_$tag',
      category: 'Trending in Technology',
      topic: '#$tag',
      postCountLabel: '$count ${count == 1 ? 'post' : 'posts'}',
    );
  }
}
