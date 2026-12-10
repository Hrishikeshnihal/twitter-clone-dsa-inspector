import 'package:flutter/material.dart';

import '../../core/theme/x_colors.dart';
import '../../models/tweet_model.dart';
import '../../providers/app_state.dart';
import '../../shared/widgets/tweet_card.dart';
import '../../shared/widgets/x_divider.dart';
import '../home/tweet_detail_screen.dart';
import '../profile/profile_screen.dart';

class BookmarksScreen extends StatelessWidget {
  const BookmarksScreen({super.key});

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);
    final List<TweetModel> bookmarks = state.bookmarkedTweets;
    final bool isDark = Theme.of(context).brightness == Brightness.dark;
    final Color secondaryText = isDark
        ? XColors.darkTextSecondary
        : XColors.lightTextSecondary;

    return Scaffold(
      appBar: AppBar(
        title: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: <Widget>[
            const Text(
              'Bookmarks',
              style: TextStyle(fontWeight: FontWeight.w700, fontSize: 19),
            ),
            Text(
              '@${state.currentUser?.handle ?? 'ada_lovelace'}',
              style: TextStyle(fontSize: 12.5, color: secondaryText),
            ),
          ],
        ),
        bottom: const PreferredSize(
          preferredSize: Size.fromHeight(1),
          child: XDivider(),
        ),
      ),
      body: bookmarks.isEmpty
          ? Center(
              child: Padding(
                padding: const EdgeInsets.all(32),
                child: Column(
                  mainAxisSize: MainAxisSize.min,
                  children: <Widget>[
                    const Text(
                      'Save posts for later',
                      style: TextStyle(
                        fontSize: 22,
                        fontWeight: FontWeight.w800,
                      ),
                    ),
                    const SizedBox(height: 8),
                    Text(
                      'Tap the bookmark icon on any post to save it here.',
                      textAlign: TextAlign.center,
                      style: TextStyle(color: secondaryText),
                    ),
                  ],
                ),
              ),
            )
          : ListView.builder(
              itemCount: bookmarks.length,
              itemBuilder: (BuildContext context, int index) {
                final TweetModel tweet = bookmarks[index];
                return TweetCard(
                  tweet: tweet,
                  onTap: () {
                    Navigator.of(context).push(
                      MaterialPageRoute<void>(
                        builder: (_) => TweetDetailScreen(tweetId: tweet.id),
                      ),
                    );
                  },
                  onAvatarTap: () {
                    Navigator.of(context).push(
                      MaterialPageRoute<void>(
                        builder: (_) =>
                            ProfileScreen(handle: tweet.authorHandle),
                      ),
                    );
                  },
                  onReplyTap: () {
                    Navigator.of(context).push(
                      MaterialPageRoute<void>(
                        builder: (_) => TweetDetailScreen(tweetId: tweet.id),
                      ),
                    );
                  },
                  onRepostTap: () => state.toggleRepost(tweet),
                  onLikeTap: () => state.toggleLike(tweet),
                  onBookmarkTap: () => state.toggleBookmark(tweet),
                  onShareTap: () {},
                );
              },
            ),
    );
  }
}
