import 'dart:async';

import 'package:flutter/material.dart';

import '../../core/networking/api_exception.dart';
import '../../core/theme/x_colors.dart';
import '../../models/trend_model.dart';
import '../../models/tweet_model.dart';
import '../../models/user_model.dart';
import '../../providers/app_state.dart';
import '../../shared/widgets/tweet_card.dart';
import '../../shared/widgets/x_avatar.dart';
import '../../shared/widgets/x_divider.dart';
import '../home/tweet_detail_screen.dart';
import '../profile/profile_screen.dart';

class ExploreScreen extends StatefulWidget {
  const ExploreScreen({super.key, required this.onOpenDrawer});

  final VoidCallback onOpenDrawer;

  @override
  State<ExploreScreen> createState() => _ExploreScreenState();
}

class _ExploreScreenState extends State<ExploreScreen> {
  final TextEditingController _searchController = TextEditingController();
  Timer? _debounce;
  int _searchSeq = 0;

  List<String> _suggestions = <String>[];
  List<TweetModel> _tweetResults = <TweetModel>[];
  UserModel? _exactUserResult;
  bool _searching = false;
  bool _hasSubmittedSearch = false;
  String? _searchError;

  @override
  void dispose() {
    _debounce?.cancel();
    _searchController.dispose();
    super.dispose();
  }

  void _onSearchChanged(String raw) {
    _debounce?.cancel();
    final String q = raw.trim();
    if (q.isEmpty) {
      ++_searchSeq;
      setState(() {
        _suggestions = <String>[];
        _tweetResults = <TweetModel>[];
        _exactUserResult = null;
        _hasSubmittedSearch = false;
        _searchError = null;
      });
      return;
    }

    final int seq = ++_searchSeq;
    _debounce = Timer(const Duration(milliseconds: 280), () async {
      try {
        final List<String> matches = await AppStateScope.of(
          context,
        ).autocomplete(q);
        if (mounted && seq == _searchSeq) {
          setState(() => _suggestions = matches);
        }
      } catch (_) {}
    });
  }

  Future<void> _executeSearch(String raw) async {
    _debounce?.cancel();
    final String q = raw.trim();
    if (q.isEmpty) return;

    final int seq = ++_searchSeq;
    setState(() {
      _searching = true;
      _hasSubmittedSearch = true;
      _searchError = null;
      _suggestions = <String>[];
    });

    final AppState state = AppStateScope.of(context);
    try {
      final List<dynamic> results = await Future.wait<dynamic>(
        <Future<dynamic>>[state.searchTweets(q), state.searchUserExact(q)],
      );
      if (!mounted || seq != _searchSeq) return;
      setState(() {
        _tweetResults = results[0] as List<TweetModel>;
        _exactUserResult = results[1] as UserModel?;
        _searching = false;
      });
    } on ApiException catch (e) {
      if (!mounted || seq != _searchSeq) return;
      setState(() {
        _searching = false;
        _searchError = e.message;
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    final AppState state = AppStateScope.of(context);
    final bool isDark = Theme.of(context).brightness == Brightness.dark;
    final Color primaryText = isDark
        ? XColors.darkTextPrimary
        : XColors.lightTextPrimary;
    final Color secondaryText = isDark
        ? XColors.darkTextSecondary
        : XColors.lightTextSecondary;
    final Color pillColor = isDark ? XColors.darkSurface : XColors.lightSurface;

    return Scaffold(
      appBar: AppBar(
        leading: IconButton(
          onPressed: widget.onOpenDrawer,
          icon: XAvatar(
            name: state.currentUser?.displayName ?? 'User',
            color: state.currentUser?.avatarColor ?? XColors.xBlue,
            radius: 15,
          ),
        ),
        titleSpacing: 0,
        title: Padding(
          padding: const EdgeInsets.only(right: 16),
          child: SizedBox(
            height: 38,
            child: TextField(
              controller: _searchController,
              onChanged: _onSearchChanged,
              onSubmitted: _executeSearch,
              textInputAction: TextInputAction.search,
              style: TextStyle(fontSize: 14, color: primaryText),
              decoration: InputDecoration(
                hintText: 'Search X',
                prefixIcon: Icon(Icons.search, size: 19, color: secondaryText),
                suffixIcon: _searchController.text.isNotEmpty
                    ? IconButton(
                        icon: const Icon(Icons.close, size: 17),
                        onPressed: () {
                          _searchController.clear();
                          _onSearchChanged('');
                        },
                      )
                    : null,
                filled: true,
                fillColor: pillColor,
                contentPadding: const EdgeInsets.symmetric(horizontal: 14),
                border: OutlineInputBorder(
                  borderRadius: BorderRadius.circular(999),
                  borderSide: BorderSide.none,
                ),
                enabledBorder: OutlineInputBorder(
                  borderRadius: BorderRadius.circular(999),
                  borderSide: BorderSide.none,
                ),
                focusedBorder: OutlineInputBorder(
                  borderRadius: BorderRadius.circular(999),
                  borderSide: const BorderSide(
                    color: XColors.xBlue,
                    width: 1.2,
                  ),
                ),
              ),
            ),
          ),
        ),
        bottom: const PreferredSize(
          preferredSize: Size.fromHeight(1),
          child: XDivider(),
        ),
      ),
      body: _buildBody(context, state, primaryText, secondaryText),
    );
  }

  Widget _buildBody(
    BuildContext context,
    AppState state,
    Color primaryText,
    Color secondaryText,
  ) {
    if (_suggestions.isNotEmpty) {
      return ListView.separated(
        itemCount: _suggestions.length,
        separatorBuilder: (_, _) => const XDivider(),
        itemBuilder: (BuildContext context, int index) {
          final String s = _suggestions[index];
          return ListTile(
            leading: Icon(Icons.search, color: secondaryText),
            title: Text(
              s,
              style: TextStyle(color: primaryText, fontWeight: FontWeight.w600),
            ),
            onTap: () {
              final String handle = s.replaceFirst(RegExp(r'^@'), '');
              Navigator.of(context).push(
                MaterialPageRoute<void>(
                  builder: (_) => ProfileScreen(handle: handle),
                ),
              );
            },
          );
        },
      );
    }

    if (_searching) {
      return const Center(child: CircularProgressIndicator());
    }

    if (_searchError != null) {
      return Center(
        child: Padding(
          padding: const EdgeInsets.all(24),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: <Widget>[
              Text(_searchError!, textAlign: TextAlign.center),
              const SizedBox(height: 12),
              FilledButton(
                onPressed: () => _executeSearch(_searchController.text),
                child: const Text('Retry'),
              ),
            ],
          ),
        ),
      );
    }

    if (_hasSubmittedSearch) {
      if (_exactUserResult == null && _tweetResults.isEmpty) {
        return Center(
          child: Text(
            'No results for "${_searchController.text.trim()}"',
            style: TextStyle(color: secondaryText),
          ),
        );
      }
      return ListView(
        children: <Widget>[
          if (_exactUserResult != null) ...<Widget>[
            ListTile(
              leading: XAvatar(
                name: _exactUserResult!.displayName,
                color: _exactUserResult!.avatarColor,
                radius: 20,
              ),
              title: Text(
                _exactUserResult!.displayName,
                style: TextStyle(
                  fontWeight: FontWeight.w700,
                  color: primaryText,
                ),
              ),
              subtitle: Text(
                '@${_exactUserResult!.handle}',
                style: TextStyle(color: secondaryText),
              ),
              onTap: () {
                Navigator.of(context).push(
                  MaterialPageRoute<void>(
                    builder: (_) =>
                        ProfileScreen(handle: _exactUserResult!.handle),
                  ),
                );
              },
            ),
            const XDivider(),
          ],
          ..._tweetResults.map(
            (TweetModel tweet) => TweetCard(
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
                    builder: (_) => ProfileScreen(handle: tweet.authorHandle),
                  ),
                );
              },
              onReplyTap: () {},
              onRepostTap: () => state.toggleRepost(tweet),
              onLikeTap: () => state.toggleLike(tweet),
              onBookmarkTap: () => state.toggleBookmark(tweet),
              onShareTap: () {},
            ),
          ),
        ],
      );
    }

    return RefreshIndicator(
      color: XColors.xBlue,
      onRefresh: () async {
        await Future.wait(<Future<void>>[
          state.loadTrends(),
          state.loadSuggestedUsers(),
        ]);
      },
      child: ListView(
        children: <Widget>[
          Padding(
            padding: const EdgeInsets.fromLTRB(16, 14, 16, 6),
            child: Text(
              'Trending',
              style: TextStyle(
                fontSize: 18,
                fontWeight: FontWeight.w800,
                color: primaryText,
              ),
            ),
          ),
          if (state.trends.isEmpty)
            Padding(
              padding: const EdgeInsets.all(16),
              child: Text(
                'No trending hashtags yet. Post with #hashtags to see them ranked here.',
                style: TextStyle(color: secondaryText),
              ),
            )
          else
            ...state.trends.map((TrendModel trend) {
              return ListTile(
                contentPadding: const EdgeInsets.symmetric(
                  horizontal: 16,
                  vertical: 4,
                ),
                title: Text(
                  trend.category,
                  style: TextStyle(fontSize: 12.5, color: secondaryText),
                ),
                subtitle: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    Text(
                      trend.topic,
                      style: TextStyle(
                        fontSize: 15.5,
                        fontWeight: FontWeight.w700,
                        color: primaryText,
                      ),
                    ),
                    Text(
                      trend.postCountLabel,
                      style: TextStyle(fontSize: 12.5, color: secondaryText),
                    ),
                  ],
                ),
                onTap: () {
                  _searchController.text = trend.topic;
                  _executeSearch(trend.topic);
                },
              );
            }),
          if (state.suggestedUsers.isNotEmpty) ...<Widget>[
            const XDivider(),
            Padding(
              padding: const EdgeInsets.fromLTRB(16, 14, 16, 6),
              child: Text(
                'Who to follow',
                style: TextStyle(
                  fontSize: 18,
                  fontWeight: FontWeight.w800,
                  color: primaryText,
                ),
              ),
            ),
            ...state.suggestedUsers.map((UserModel user) {
              return ListTile(
                leading: XAvatar(
                  name: user.displayName,
                  color: user.avatarColor,
                  radius: 20,
                ),
                title: Text(
                  user.displayName,
                  style: TextStyle(
                    fontWeight: FontWeight.w700,
                    color: primaryText,
                  ),
                ),
                subtitle: Text(
                  '@${user.handle}',
                  style: TextStyle(color: secondaryText),
                ),
                trailing: OutlinedButton(
                  onPressed: () =>
                      state.toggleFollow(user.handle, user.isFollowing),
                  style: OutlinedButton.styleFrom(shape: const StadiumBorder()),
                  child: Text(user.isFollowing ? 'Following' : 'Follow'),
                ),
                onTap: () {
                  Navigator.of(context).push(
                    MaterialPageRoute<void>(
                      builder: (_) => ProfileScreen(handle: user.handle),
                    ),
                  );
                },
              );
            }),
          ],
        ],
      ),
    );
  }
}
