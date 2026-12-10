import 'package:flutter/material.dart';

import '../../core/networking/api_exception.dart';
import '../../core/theme/x_colors.dart';
import '../../core/utils/time_formatter.dart';
import '../../core/utils/validators.dart';
import '../../models/reply_node.dart';
import '../../models/tweet_model.dart';
import '../../providers/app_state.dart';
import '../../shared/widgets/tweet_card.dart';
import '../../shared/widgets/x_avatar.dart';
import '../../shared/widgets/x_divider.dart';
import '../profile/profile_screen.dart';

class TweetDetailScreen extends StatefulWidget {
  const TweetDetailScreen({super.key, required this.tweetId});

  final String tweetId;

  @override
  State<TweetDetailScreen> createState() => _TweetDetailScreenState();
}

class _TweetDetailScreenState extends State<TweetDetailScreen> {
  final TextEditingController _replyController = TextEditingController();
  TweetModel? _fetchedTweet;
  List<ReplyNode> _replies = <ReplyNode>[];
  bool _loadingReplies = true;
  bool _sendingReply = false;
  String? _error;

  @override
  void initState() {
    super.initState();
    WidgetsBinding.instance.addPostFrameCallback((_) => _loadData());
  }

  @override
  void dispose() {
    _replyController.dispose();
    super.dispose();
  }

  Future<void> _loadData() async {
    final AppState state = AppStateScope.of(context);
    try {
      final List<dynamic> results = await Future.wait<dynamic>(
        <Future<dynamic>>[
          state.fetchTweetById(widget.tweetId),
          state.fetchReplies(widget.tweetId),
        ],
      );
      if (mounted) {
        setState(() {
          _fetchedTweet = results[0] as TweetModel;
          _replies = results[1] as List<ReplyNode>;
          _loadingReplies = false;
          _error = null;
        });
      }
    } on ApiException catch (e) {
      if (mounted) {
        setState(() {
          _loadingReplies = false;
          _error = e.message;
        });
      }
    }
  }

  Future<void> _sendReply() async {
    if (Validators.tweetBody(_replyController.text) != null || _sendingReply) {
      return;
    }
    setState(() => _sendingReply = true);
    final AppState state = AppStateScope.of(context);
    try {
      await state.addReply(
        parentTweetId: widget.tweetId,
        body: _replyController.text,
      );
      _replyController.clear();
      await _loadData();
    } on ApiException catch (e) {
      if (mounted) {
        ScaffoldMessenger.of(
          context,
        ).showSnackBar(SnackBar(content: Text(e.message)));
      }
    } finally {
      if (mounted) {
        setState(() => _sendingReply = false);
      }
    }
  }

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);
    final TweetModel? tweet =
        state.forYouTweets.cast<TweetModel?>().firstWhere(
          (TweetModel? t) => t?.id == widget.tweetId,
          orElse: () => null,
        ) ??
        _fetchedTweet;

    final bool isDark = Theme.of(context).brightness == Brightness.dark;
    final Color primaryText = isDark
        ? XColors.darkTextPrimary
        : XColors.lightTextPrimary;
    final Color secondaryText = isDark
        ? XColors.darkTextSecondary
        : XColors.lightTextSecondary;

    if (tweet == null) {
      return Scaffold(
        appBar: AppBar(title: const Text('Post')),
        body: Center(
          child: _loadingReplies
              ? const CircularProgressIndicator()
              : Text(_error ?? 'Post not found.'),
        ),
      );
    }

    final bool isOwn = state.currentUser?.handle == tweet.authorHandle;

    return Scaffold(
      appBar: AppBar(
        title: const Text(
          'Post',
          style: TextStyle(fontWeight: FontWeight.w700, fontSize: 19),
        ),
        actions: <Widget>[
          if (isOwn)
            IconButton(
              tooltip: 'Delete post',
              icon: const Icon(Icons.delete_outline, color: XColors.dangerRed),
              onPressed: () async {
                try {
                  await state.deleteTweet(tweet.id);
                  if (context.mounted) Navigator.of(context).pop();
                } on ApiException catch (e) {
                  if (context.mounted) {
                    ScaffoldMessenger.of(
                      context,
                    ).showSnackBar(SnackBar(content: Text(e.message)));
                  }
                }
              },
            ),
        ],
        bottom: const PreferredSize(
          preferredSize: Size.fromHeight(1),
          child: XDivider(),
        ),
      ),
      body: Column(
        children: <Widget>[
          Expanded(
            child: ListView(
              children: <Widget>[
                Padding(
                  padding: const EdgeInsets.all(16),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: <Widget>[
                      Row(
                        children: <Widget>[
                          GestureDetector(
                            onTap: () {
                              Navigator.of(context).push(
                                MaterialPageRoute<void>(
                                  builder: (_) =>
                                      ProfileScreen(handle: tweet.authorHandle),
                                ),
                              );
                            },
                            child: XAvatar(
                              name: tweet.authorName,
                              color: tweet.authorAvatarColor,
                              radius: 22,
                            ),
                          ),
                          const SizedBox(width: 12),
                          Column(
                            crossAxisAlignment: CrossAxisAlignment.start,
                            children: <Widget>[
                              Row(
                                children: <Widget>[
                                  Text(
                                    tweet.authorName,
                                    style: TextStyle(
                                      fontWeight: FontWeight.w700,
                                      fontSize: 16,
                                      color: primaryText,
                                    ),
                                  ),
                                  if (tweet.authorVerified) ...<Widget>[
                                    const SizedBox(width: 4),
                                    const Icon(
                                      Icons.verified,
                                      size: 16,
                                      color: XColors.verifiedBlue,
                                    ),
                                  ],
                                ],
                              ),
                              Text(
                                '@${tweet.authorHandle}',
                                style: TextStyle(
                                  fontSize: 14,
                                  color: secondaryText,
                                ),
                              ),
                            ],
                          ),
                        ],
                      ),
                      const SizedBox(height: 14),
                      Text(
                        tweet.body,
                        style: TextStyle(
                          fontSize: 17,
                          height: 1.4,
                          color: primaryText,
                        ),
                      ),
                      const SizedBox(height: 12),
                      Text(
                        '${TimeFormatter.relativeShort(tweet.createdAt)} · ${TimeFormatter.compactCount(tweet.viewCount)} Views',
                        style: TextStyle(fontSize: 14, color: secondaryText),
                      ),
                      const SizedBox(height: 12),
                      const XDivider(),
                      const SizedBox(height: 10),
                      Row(
                        mainAxisAlignment: MainAxisAlignment.spaceAround,
                        children: <Widget>[
                          IconButton(
                            onPressed: () {},
                            icon: Icon(
                              Icons.chat_bubble_outline_rounded,
                              color: secondaryText,
                            ),
                          ),
                          IconButton(
                            onPressed: () => state.toggleRepost(tweet),
                            icon: Icon(
                              Icons.repeat_rounded,
                              color: tweet.isReposted
                                  ? XColors.repostGreen
                                  : secondaryText,
                            ),
                          ),
                          IconButton(
                            onPressed: () => state.toggleLike(tweet),
                            icon: Icon(
                              tweet.isLiked
                                  ? Icons.favorite_rounded
                                  : Icons.favorite_border_rounded,
                              color: tweet.isLiked
                                  ? XColors.likePink
                                  : secondaryText,
                            ),
                          ),
                          IconButton(
                            onPressed: () => state.toggleBookmark(tweet),
                            icon: Icon(
                              tweet.isBookmarked
                                  ? Icons.bookmark_rounded
                                  : Icons.bookmark_border_rounded,
                              color: tweet.isBookmarked
                                  ? XColors.xBlue
                                  : secondaryText,
                            ),
                          ),
                        ],
                      ),
                    ],
                  ),
                ),
                const XDivider(),
                if (_loadingReplies)
                  const Padding(
                    padding: EdgeInsets.all(24),
                    child: Center(child: CircularProgressIndicator()),
                  )
                else if (_replies.isEmpty)
                  Padding(
                    padding: const EdgeInsets.all(24),
                    child: Text(
                      'No replies yet. Be the first to reply.',
                      style: TextStyle(color: secondaryText),
                    ),
                  )
                else
                  ..._replies.map(
                    (ReplyNode node) => TweetCard(
                      tweet: node.tweet,
                      onTap: () {},
                      onAvatarTap: () {
                        Navigator.of(context).push(
                          MaterialPageRoute<void>(
                            builder: (_) =>
                                ProfileScreen(handle: node.tweet.authorHandle),
                          ),
                        );
                      },
                      onReplyTap: () {},
                      onRepostTap: () {},
                      onLikeTap: () {},
                      onBookmarkTap: () {},
                      onShareTap: () {},
                    ),
                  ),
              ],
            ),
          ),
          const XDivider(),
          SafeArea(
            top: false,
            child: Padding(
              padding: const EdgeInsets.fromLTRB(16, 8, 12, 8),
              child: Row(
                children: <Widget>[
                  Expanded(
                    child: TextField(
                      controller: _replyController,
                      maxLength: 280,
                      onChanged: (_) => setState(() {}),
                      decoration: const InputDecoration(
                        hintText: 'Post your reply',
                        counterText: '',
                        border: InputBorder.none,
                        enabledBorder: InputBorder.none,
                        focusedBorder: InputBorder.none,
                      ),
                    ),
                  ),
                  FilledButton(
                    onPressed:
                        _replyController.text.trim().isEmpty || _sendingReply
                        ? null
                        : _sendReply,
                    style: FilledButton.styleFrom(
                      backgroundColor: XColors.xBlue,
                      shape: const StadiumBorder(),
                    ),
                    child: _sendingReply
                        ? const SizedBox(
                            width: 14,
                            height: 14,
                            child: CircularProgressIndicator(
                              strokeWidth: 2,
                              color: Colors.white,
                            ),
                          )
                        : const Text(
                            'Reply',
                            style: TextStyle(fontWeight: FontWeight.w700),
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
