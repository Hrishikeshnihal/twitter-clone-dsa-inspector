import 'package:flutter/material.dart';

import '../../core/networking/api_exception.dart';
import '../../core/theme/x_colors.dart';
import '../../models/tweet_model.dart';
import '../../models/user_model.dart';
import '../../providers/app_state.dart';
import '../../shared/widgets/tweet_card.dart';
import '../../shared/widgets/x_avatar.dart';
import '../../shared/widgets/x_divider.dart';
import '../home/tweet_detail_screen.dart';
import '../messages/chat_screen.dart';
import 'edit_profile_screen.dart';

class ProfileScreen extends StatefulWidget {
  const ProfileScreen({super.key, required this.handle});

  final String handle;

  @override
  State<ProfileScreen> createState() => _ProfileScreenState();
}

class _ProfileScreenState extends State<ProfileScreen>
    with SingleTickerProviderStateMixin {
  late final TabController _tabController;
  UserModel? _loadedUser;
  List<TweetModel> _userPosts = <TweetModel>[];
  bool _loading = true;
  String? _error;

  @override
  void initState() {
    super.initState();
    _tabController = TabController(length: 4, vsync: this);
    WidgetsBinding.instance.addPostFrameCallback((_) => _loadProfile());
  }

  Future<void> _loadProfile() async {
    final AppState state = AppStateScope.of(context);
    try {
      final List<dynamic> results =
          await Future.wait<dynamic>(<Future<dynamic>>[
            state.fetchUserProfile(widget.handle),
            state.fetchUserPosts(widget.handle),
          ]);
      if (mounted) {
        setState(() {
          _loadedUser = results[0] as UserModel;
          _userPosts = results[1] as List<TweetModel>;
          _loading = false;
          _error = null;
        });
      }
    } on ApiException catch (e) {
      if (mounted) {
        setState(() {
          _loading = false;
          _error = e.message;
        });
      }
    } catch (e) {
      if (mounted) {
        setState(() {
          _loading = false;
          _error = 'Failed to load profile: $e';
        });
      }
    }
  }

  Future<void> _openFollowList({required bool followers}) async {
    final AppState state = AppStateScope.of(context);
    final List<UserModel> users = followers
        ? await state.fetchFollowers(widget.handle)
        : await state.fetchFollowing(widget.handle);
    if (!mounted) return;
    await showModalBottomSheet<void>(
      context: context,
      backgroundColor: Theme.of(context).scaffoldBackgroundColor,
      builder: (BuildContext ctx) {
        return SafeArea(
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: <Widget>[
              Padding(
                padding: const EdgeInsets.all(14),
                child: Text(
                  followers ? 'Followers' : 'Following',
                  style: const TextStyle(
                    fontWeight: FontWeight.w800,
                    fontSize: 17,
                  ),
                ),
              ),
              const XDivider(),
              if (users.isEmpty)
                const Padding(
                  padding: EdgeInsets.all(24),
                  child: Text('None yet.'),
                )
              else
                Flexible(
                  child: ListView.builder(
                    shrinkWrap: true,
                    itemCount: users.length,
                    itemBuilder: (BuildContext c, int i) {
                      final UserModel u = users[i];
                      return ListTile(
                        leading: XAvatar(
                          name: u.displayName,
                          color: u.avatarColor,
                          radius: 18,
                        ),
                        title: Text(
                          u.displayName,
                          style: const TextStyle(fontWeight: FontWeight.w700),
                        ),
                        subtitle: Text('@${u.handle}'),
                        onTap: () {
                          Navigator.of(ctx).pop();
                          Navigator.of(context).push(
                            MaterialPageRoute<void>(
                              builder: (_) => ProfileScreen(handle: u.handle),
                            ),
                          );
                        },
                      );
                    },
                  ),
                ),
            ],
          ),
        );
      },
    );
  }

  @override
  void dispose() {
    _tabController.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);
    final bool isCurrentUser = state.currentUser?.handle == widget.handle;
    final UserModel? user =
        _loadedUser ?? (isCurrentUser ? state.currentUser : null);

    final bool isDark = Theme.of(context).brightness == Brightness.dark;
    final Color primaryText = isDark
        ? XColors.darkTextPrimary
        : XColors.lightTextPrimary;
    final Color secondaryText = isDark
        ? XColors.darkTextSecondary
        : XColors.lightTextSecondary;
    final Color bg = Theme.of(context).scaffoldBackgroundColor;

    if (_loading && user == null) {
      return const Scaffold(body: Center(child: CircularProgressIndicator()));
    }

    if (_error != null && user == null) {
      return Scaffold(
        appBar: AppBar(),
        body: Center(
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: <Widget>[
              Text(_error!),
              const SizedBox(height: 10),
              FilledButton(onPressed: _loadProfile, child: const Text('Retry')),
            ],
          ),
        ),
      );
    }

    if (user == null) {
      return const Scaffold(body: Center(child: Text('User not found.')));
    }

    final List<TweetModel> likedPosts = isCurrentUser
        ? state.forYouTweets.where((TweetModel t) => t.isLiked).toList()
        : <TweetModel>[];

    return Scaffold(
      body: NestedScrollView(
        headerSliverBuilder: (BuildContext context, bool innerBoxIsScrolled) {
          return <Widget>[
            SliverAppBar(
              pinned: true,
              backgroundColor: innerBoxIsScrolled ? bg : user.bannerColor,
              surfaceTintColor: Colors.transparent,
              title: innerBoxIsScrolled
                  ? Text(
                      user.displayName,
                      style: const TextStyle(
                        fontWeight: FontWeight.w700,
                        fontSize: 17,
                      ),
                    )
                  : null,
            ),
            SliverToBoxAdapter(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: <Widget>[
                  Container(height: 52, color: user.bannerColor),
                  Padding(
                    padding: const EdgeInsets.fromLTRB(16, 0, 16, 12),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: <Widget>[
                        Row(
                          mainAxisAlignment: MainAxisAlignment.spaceBetween,
                          crossAxisAlignment: CrossAxisAlignment.end,
                          children: <Widget>[
                            Transform.translate(
                              offset: const Offset(0, -34),
                              child: XAvatar(
                                name: user.displayName,
                                color: user.avatarColor,
                                radius: 34,
                                borderColor: bg,
                                borderWidth: 3.5,
                              ),
                            ),
                            Padding(
                              padding: const EdgeInsets.only(top: 10),
                              child: isCurrentUser
                                  ? OutlinedButton(
                                      onPressed: () async {
                                        await Navigator.of(context).push(
                                          MaterialPageRoute<void>(
                                            builder: (_) =>
                                                const EditProfileScreen(),
                                          ),
                                        );
                                        await _loadProfile();
                                      },
                                      style: OutlinedButton.styleFrom(
                                        foregroundColor: primaryText,
                                        side: BorderSide(
                                          color: isDark
                                              ? XColors.darkBorder
                                              : XColors.lightDivider,
                                        ),
                                        shape: const StadiumBorder(),
                                      ),
                                      child: const Text(
                                        'Edit profile',
                                        style: TextStyle(
                                          fontWeight: FontWeight.w700,
                                        ),
                                      ),
                                    )
                                  : Row(
                                      mainAxisSize: MainAxisSize.min,
                                      children: <Widget>[
                                        IconButton(
                                          tooltip: 'Message',
                                          onPressed: () async {
                                            try {
                                              final conv = await state
                                                  .createOrOpenConversation(
                                                    user.handle,
                                                  );
                                              if (!context.mounted) return;
                                              Navigator.of(context).push(
                                                MaterialPageRoute<void>(
                                                  builder: (_) => ChatScreen(
                                                    conversationId: conv.id,
                                                  ),
                                                ),
                                              );
                                            } on ApiException catch (e) {
                                              if (context.mounted) {
                                                ScaffoldMessenger.of(
                                                  context,
                                                ).showSnackBar(
                                                  SnackBar(
                                                    content: Text(e.message),
                                                  ),
                                                );
                                              }
                                            } catch (e) {
                                              if (context.mounted) {
                                                ScaffoldMessenger.of(
                                                  context,
                                                ).showSnackBar(
                                                  SnackBar(
                                                    content: Text(
                                                      'Unable to open chat: $e',
                                                    ),
                                                  ),
                                                );
                                              }
                                            }
                                          },
                                          style: IconButton.styleFrom(
                                            foregroundColor: primaryText,
                                            side: BorderSide(
                                              color: isDark
                                                  ? XColors.darkBorder
                                                  : XColors.lightDivider,
                                            ),
                                          ),
                                          icon: const Icon(
                                            Icons.mail_outline_rounded,
                                            size: 20,
                                          ),
                                        ),
                                        const SizedBox(width: 8),
                                        FilledButton(
                                          onPressed: () async {
                                            try {
                                              await state.toggleFollow(
                                                user.handle,
                                                user.isFollowing,
                                              );
                                              await _loadProfile();
                                            } on ApiException catch (e) {
                                              if (context.mounted) {
                                                ScaffoldMessenger.of(
                                                  context,
                                                ).showSnackBar(
                                                  SnackBar(
                                                    content: Text(e.message),
                                                  ),
                                                );
                                              }
                                            }
                                          },
                                          style: FilledButton.styleFrom(
                                            backgroundColor: user.isFollowing
                                                ? Colors.transparent
                                                : (isDark
                                                      ? Colors.white
                                                      : XColors
                                                            .lightTextPrimary),
                                            foregroundColor: user.isFollowing
                                                ? primaryText
                                                : (isDark
                                                      ? Colors.black
                                                      : Colors.white),
                                            side: user.isFollowing
                                                ? BorderSide(
                                                    color: isDark
                                                        ? XColors.darkBorder
                                                        : XColors.lightDivider,
                                                  )
                                                : null,
                                            shape: const StadiumBorder(),
                                          ),
                                          child: Text(
                                            user.isFollowing
                                                ? 'Following'
                                                : 'Follow',
                                            style: const TextStyle(
                                              fontWeight: FontWeight.w700,
                                            ),
                                          ),
                                        ),
                                      ],
                                    ),
                            ),
                          ],
                        ),
                        Row(
                          children: <Widget>[
                            Text(
                              user.displayName,
                              style: TextStyle(
                                fontSize: 21,
                                fontWeight: FontWeight.w800,
                                color: primaryText,
                              ),
                            ),
                            if (user.verified) ...<Widget>[
                              const SizedBox(width: 5),
                              const Icon(
                                Icons.verified,
                                size: 18,
                                color: XColors.verifiedBlue,
                              ),
                            ],
                          ],
                        ),
                        Text(
                          '@${user.handle}',
                          style: TextStyle(
                            fontSize: 14.5,
                            color: secondaryText,
                          ),
                        ),
                        if (user.bio.isNotEmpty) ...<Widget>[
                          const SizedBox(height: 10),
                          Text(
                            user.bio,
                            style: TextStyle(
                              fontSize: 14.5,
                              height: 1.35,
                              color: primaryText,
                            ),
                          ),
                        ],
                        const SizedBox(height: 10),
                        Row(
                          children: <Widget>[
                            Icon(
                              Icons.calendar_today_outlined,
                              size: 14,
                              color: secondaryText,
                            ),
                            const SizedBox(width: 6),
                            Text(
                              user.joinedLabel,
                              style: TextStyle(
                                fontSize: 13.5,
                                color: secondaryText,
                              ),
                            ),
                          ],
                        ),
                        const SizedBox(height: 10),
                        Row(
                          children: <Widget>[
                            InkWell(
                              onTap: () => _openFollowList(followers: false),
                              child: Row(
                                children: <Widget>[
                                  Text(
                                    '${user.followingCount}',
                                    style: TextStyle(
                                      fontWeight: FontWeight.w700,
                                      color: primaryText,
                                    ),
                                  ),
                                  Text(
                                    ' Following   ',
                                    style: TextStyle(color: secondaryText),
                                  ),
                                ],
                              ),
                            ),
                            InkWell(
                              onTap: () => _openFollowList(followers: true),
                              child: Row(
                                children: <Widget>[
                                  Text(
                                    '${user.followersCount}',
                                    style: TextStyle(
                                      fontWeight: FontWeight.w700,
                                      color: primaryText,
                                    ),
                                  ),
                                  Text(
                                    ' Followers',
                                    style: TextStyle(color: secondaryText),
                                  ),
                                ],
                              ),
                            ),
                          ],
                        ),
                      ],
                    ),
                  ),
                ],
              ),
            ),
            SliverPersistentHeader(
              pinned: true,
              delegate: _TabBarHeaderDelegate(
                backgroundColor: bg,
                tabBar: TabBar(
                  controller: _tabController,
                  indicatorSize: TabBarIndicatorSize.label,
                  indicatorWeight: 3,
                  labelStyle: const TextStyle(
                    fontWeight: FontWeight.w700,
                    fontSize: 14,
                  ),
                  tabs: const <Tab>[
                    Tab(text: 'Posts'),
                    Tab(text: 'Replies'),
                    Tab(text: 'Media'),
                    Tab(text: 'Likes'),
                  ],
                ),
              ),
            ),
          ];
        },
        body: TabBarView(
          controller: _tabController,
          children: <Widget>[
            _ProfileTweetList(tweets: _userPosts, emptyText: 'No posts yet.'),
            const _ProfileTweetList(
              tweets: <TweetModel>[],
              emptyText:
                  'User replies tab requires a dedicated backend endpoint (not yet wired).',
            ),
            const _ProfileTweetList(
              tweets: <TweetModel>[],
              emptyText: 'Media uploads are not yet supported by the backend.',
            ),
            _ProfileTweetList(
              tweets: likedPosts,
              emptyText: isCurrentUser
                  ? 'No liked posts in your current feed.'
                  : 'Other users\' likes are private.',
            ),
          ],
        ),
      ),
    );
  }
}

class _TabBarHeaderDelegate extends SliverPersistentHeaderDelegate {
  const _TabBarHeaderDelegate({
    required this.tabBar,
    required this.backgroundColor,
  });

  final TabBar tabBar;
  final Color backgroundColor;

  @override
  double get minExtent => tabBar.preferredSize.height + 1;

  @override
  double get maxExtent => tabBar.preferredSize.height + 1;

  @override
  Widget build(
    BuildContext context,
    double shrinkOffset,
    bool overlapsContent,
  ) {
    return SizedBox.expand(
      child: Container(
        color: backgroundColor,
        child: Column(
          children: <Widget>[
            Expanded(child: tabBar),
            const XDivider(),
          ],
        ),
      ),
    );
  }

  @override
  bool shouldRebuild(covariant _TabBarHeaderDelegate oldDelegate) =>
      oldDelegate.backgroundColor != backgroundColor;
}

class _ProfileTweetList extends StatelessWidget {
  const _ProfileTweetList({required this.tweets, required this.emptyText});

  final List<TweetModel> tweets;
  final String emptyText;

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);
    if (tweets.isEmpty) {
      return Center(
        child: Padding(
          padding: const EdgeInsets.all(24),
          child: Text(emptyText, textAlign: TextAlign.center),
        ),
      );
    }
    return ListView.builder(
      itemCount: tweets.length,
      itemBuilder: (BuildContext context, int index) {
        final TweetModel tweet = tweets[index];
        return TweetCard(
          tweet: tweet,
          onTap: () {
            Navigator.of(context).push(
              MaterialPageRoute<void>(
                builder: (_) => TweetDetailScreen(tweetId: tweet.id),
              ),
            );
          },
          onAvatarTap: () {},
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
    );
  }
}
