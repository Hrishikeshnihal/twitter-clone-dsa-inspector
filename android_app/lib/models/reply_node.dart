import 'tweet_model.dart';
import 'user_model.dart';

/// Model representing a reply item returned by the C++ Reply SinglyLinkedList API.
class ReplyNode {
  const ReplyNode({required this.tweet, this.children = const <ReplyNode>[]});

  final TweetModel tweet;
  final List<ReplyNode> children;

  factory ReplyNode.fromJson(Map<String, dynamic> json) {
    final String handle = json['author_handle'] as String? ?? 'user';
    final int createdMs =
        (json['created_at_ms'] as num?)?.toInt() ??
        DateTime.now().millisecondsSinceEpoch;
    return ReplyNode(
      tweet: TweetModel(
        id: (json['id'] ?? '').toString(),
        authorId: (json['author_id'] ?? '').toString(),
        authorName: handle,
        authorHandle: handle,
        authorAvatarColor: UserModel.colorForHandle(handle),
        body: json['body'] as String? ?? '',
        createdAt: DateTime.fromMillisecondsSinceEpoch(createdMs),
        isReply: true,
        parentTweetId: (json['parent_tweet_id'] ?? '').toString(),
      ),
    );
  }
}
