import 'package:flutter/material.dart';

import '../../core/networking/api_exception.dart';
import '../../core/theme/x_colors.dart';
import '../../models/tweet_model.dart';
import '../../models/user_model.dart';
import '../../providers/app_state.dart';
import '../../shared/widgets/tweet_card.dart';
import '../../shared/widgets/x_avatar.dart';
import '../../shared/widgets/x_divider.dart';
import '../../shared/widgets/x_logo.dart';
import '../profile/profile_screen.dart';
import 'tweet_detail_screen.dart';

class HomeScreen extends StatefulWidget {
  const HomeScreen({super.key, required this.onOpenDrawer});

  final VoidCallback onOpenDrawer;

  @override
  State<HomeScreen> createState() => _HomeScreenState();
}

class _HomeScreenState extends State<HomeScreen>
    with SingleTickerProviderStateMixin {
  late final TabController _tabController;

  @override
  void initState() {
    super.initState();
    _tabController = TabController(length: 2, vsync: this);
  }

  @override
  void dispose() {
    _tabController.dispose();
    super.dispose();
  }

  void _openTweetDetail(TweetModel tweet) {
    Navigator.of(context).push(
      MaterialPageRoute<void>(
        builder: (_) => TweetDetailScreen(tweetId: tweet.id),
      ),
    );
  }

  void _openUserProfile(String handle) {
    Navigator.of(context).push(
      MaterialPageRoute<void>(builder: (_) => ProfileScreen(handle: handle)),
    );
  }

  Future<void> _deleteAndOfferUndo(TweetModel tweet) async {
    final AppState state = AppStateScope.of(context);
    final ScaffoldMessengerState messenger = ScaffoldMessenger.of(context);
    try {
      await state.deleteTweet(tweet.id);
      if (!mounted) return;
      messenger.hideCurrentSnackBar();
      messenger.showSnackBar(
        SnackBar(
          content: const Text('Post deleted'),
          action: SnackBarAction(
            label: 'Undo',
            onPressed: () async {
              try {
                await state.undoDeleteTweet();
              } on ApiException catch (e) {
                if (mounted) {
                  messenger.showSnackBar(SnackBar(content: Text(e.message)));
                }
              }
            },
          ),
        ),
      );
    } on ApiException catch (e) {
      if (mounted) {
        messenger.showSnackBar(SnackBar(content: Text(e.message)));
      }
    }
  }

  Future<void> _showMoreSheet(TweetModel tweet) async {
    final AppState state = AppStateScope.of(context);
    final bool isOwn = state.currentUser?.handle == tweet.authorHandle;

    await showModalBottomSheet<void>(
      context: context,
      backgroundColor: Theme.of(context).scaffoldBackgroundColor,
      builder: (BuildContext ctx) {
        return SafeArea(
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: <Widget>[
              if (isOwn)
                ListTile(
                  leading: const Icon(
                    Icons.delete_outline,
                    color: XColors.dangerRed,
                  ),
                  title: const Text(
                    'Delete post',
                    style: TextStyle(
                      color: XColors.dangerRed,
                      fontWeight: FontWeight.w600,
                    ),
                  ),
                  onTap: () {
                    Navigator.of(ctx).pop();
                    _deleteAndOfferUndo(tweet);
                  },
                ),
              ListTile(
                leading: const Icon(Icons.person_outline),
                title: Text('View @${tweet.authorHandle}'),
                onTap: () {
                  Navigator.of(ctx).pop();
                  _openUserProfile(tweet.authorHandle);
                },
              ),
            ],
          ),
        );
      },
    );
  }

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);
    final UserModel? user = state.currentUser;

    return NestedScrollView(
      headerSliverBuilder: (BuildContext context, bool innerBoxIsScrolled) {
        return <Widget>[
          SliverAppBar(
            floating: true,
            pinned: true,
            snap: true,
            leading: IconButton(
              onPressed: widget.onOpenDrawer,
              icon: XAvatar(
                name: user?.displayName ?? 'User',
                color: user?.avatarColor ?? XColors.xBlue,
                radius: 15,
              ),
            ),
            centerTitle: true,
            title: const XLogo(size: 24),
            bottom: PreferredSize(
              preferredSize: const Size.fromHeight(46),
              child: Column(
                mainAxisSize: MainAxisSize.min,
                children: <Widget>[
                  TabBar(
                    controller: _tabController,
                    indicatorSize: TabBarIndicatorSize.label,
                    indicatorWeight: 3,
                    labelStyle: const TextStyle(
                      fontWeight: FontWeight.w700,
                      fontSize: 15,
                    ),
                    unselectedLabelStyle: const TextStyle(
                      fontWeight: FontWeight.w500,
                      fontSize: 15,
                    ),
                    tabs: const <Tab>[
                      Tab(text: 'For you'),
                      Tab(text: 'Following'),
                    ],
                  ),
                  const XDivider(),
                ],
              ),
            ),
          ),
        ];
      },
      body: TabBarView(
        controller: _tabController,
        children: <Widget>[
          _TimelineListView(
            tweets: state.forYouTweets,
            loading: state.timelineLoading,
            loadingMore: state.loadingMoreForYou,
            error: state.timelineError,
            emptyMessage: 'No posts yet. Tap + to publish the first post!',
            onRefresh: state.refreshTimeline,
            onLoadMore: state.loadMoreForYou,
            onTweetTap: _openTweetDetail,
            onAvatarTap: _openUserProfile,
            onMoreTap: _showMoreSheet,
          ),
          _TimelineListView(
            tweets: state.followingTweets,
            loading: state.timelineLoading,
            loadingMore: state.loadingMoreFollowing,
            error: state.timelineError,
            emptyMessage: 'Follow accounts in Explore to see their posts here.',
            onRefresh: state.refreshTimeline,
            onLoadMore: state.loadMoreFollowing,
            onTweetTap: _openTweetDetail,
            onAvatarTap: _openUserProfile,
            onMoreTap: _showMoreSheet,
          ),
        ],
      ),
    );
  }
}

class _TimelineListView extends StatelessWidget {
  const _TimelineListView({
    required this.tweets,
    required this.loading,
    required this.loadingMore,
    required this.error,
    required this.emptyMessage,
    required this.onRefresh,
    required this.onLoadMore,
    required this.onTweetTap,
    required this.onAvatarTap,
    required this.onMoreTap,
  });

  final List<TweetModel> tweets;
  final bool loading;
  final bool loadingMore;
  final String? error;
  final String emptyMessage;
  final Future<void> Function() onRefresh;
  final Future<void> Function() onLoadMore;
  final void Function(TweetModel) onTweetTap;
  final void Function(String handle) onAvatarTap;
  final void Function(TweetModel) onMoreTap;

  Future<void> _guardedAction(
    BuildContext context,
    Future<void> Function() action,
  ) async {
    try {
      await action();
    } on ApiException catch (e) {
      if (context.mounted) {
        ScaffoldMessenger.of(
          context,
        ).showSnackBar(SnackBar(content: Text(e.message)));
      }
    }
  }

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);

    if (loading && tweets.isEmpty) {
      return const Center(child: CircularProgressIndicator());
    }

    if (error != null && tweets.isEmpty) {
      return Center(
        child: Padding(
          padding: const EdgeInsets.all(24),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: <Widget>[
              Text(error!, textAlign: TextAlign.center),
              const SizedBox(height: 12),
              FilledButton(onPressed: onRefresh, child: const Text('Retry')),
            ],
          ),
        ),
      );
    }

    return NotificationListener<ScrollNotification>(
      onNotification: (ScrollNotification info) {
        if (info.metrics.pixels >= info.metrics.maxScrollExtent - 240) {
          onLoadMore();
        }
        return false;
      },
      child: RefreshIndicator(
        color: XColors.xBlue,
        onRefresh: onRefresh,
        child: tweets.isEmpty
            ? ListView(
                children: <Widget>[
                  const SizedBox(height: 80),
                  Center(
                    child: Padding(
                      padding: const EdgeInsets.symmetric(horizontal: 24),
                      child: Text(emptyMessage, textAlign: TextAlign.center),
                    ),
                  ),
                ],
              )
            : ListView.builder(
                padding: const EdgeInsets.only(bottom: 84),
                itemCount: tweets.length + (loadingMore ? 1 : 0),
                itemBuilder: (BuildContext context, int index) {
                  if (index >= tweets.length) {
                    return const Padding(
                      padding: EdgeInsets.all(16),
                      child: Center(
                        child: CircularProgressIndicator(strokeWidth: 2),
                      ),
                    );
                  }
                  final TweetModel tweet = tweets[index];
                  return TweetCard(
                    tweet: tweet,
                    onTap: () => onTweetTap(tweet),
                    onAvatarTap: () => onAvatarTap(tweet.authorHandle),
                    onReplyTap: () => onTweetTap(tweet),
                    onRepostTap: () => _guardedAction(
                      context,
                      () => state.toggleRepost(tweet),
                    ),
                    onLikeTap: () =>
                        _guardedAction(context, () => state.toggleLike(tweet)),
                    onBookmarkTap: () => _guardedAction(
                      context,
                      () => state.toggleBookmark(tweet),
                    ),
                    onShareTap: () {
                      ScaffoldMessenger.of(context).showSnackBar(
                        SnackBar(
                          content: Text(
                            'Post #${tweet.id} by @${tweet.authorHandle}',
                          ),
                        ),
                      );
                    },
                    onMoreTap: () => onMoreTap(tweet),
                  );
                },
              ),
      ),
    );
  }
}
