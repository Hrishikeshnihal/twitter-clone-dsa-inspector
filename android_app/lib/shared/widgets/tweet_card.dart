import 'package:flutter/material.dart';

import '../../core/theme/x_colors.dart';
import '../../core/utils/time_formatter.dart';
import '../../models/tweet_model.dart';
import 'x_avatar.dart';
import 'x_divider.dart';

class TweetCard extends StatelessWidget {
  const TweetCard({
    super.key,
    required this.tweet,
    required this.onTap,
    required this.onAvatarTap,
    required this.onReplyTap,
    required this.onRepostTap,
    required this.onLikeTap,
    required this.onBookmarkTap,
    required this.onShareTap,
    this.onMoreTap,
    this.showDivider = true,
  });

  final TweetModel tweet;
  final VoidCallback onTap;
  final VoidCallback onAvatarTap;
  final VoidCallback onReplyTap;
  final VoidCallback onRepostTap;
  final VoidCallback onLikeTap;
  final VoidCallback onBookmarkTap;
  final VoidCallback onShareTap;
  final VoidCallback? onMoreTap;
  final bool showDivider;

  @override
  Widget build(BuildContext context) {
    final bool isDark = Theme.of(context).brightness == Brightness.dark;
    final Color primaryText = isDark
        ? XColors.darkTextPrimary
        : XColors.lightTextPrimary;
    final Color secondaryText = isDark
        ? XColors.darkTextSecondary
        : XColors.lightTextSecondary;
    final Color borderColor = isDark
        ? XColors.darkBorder
        : XColors.lightDivider;

    return Column(
      mainAxisSize: MainAxisSize.min,
      children: <Widget>[
        InkWell(
          onTap: onTap,
          child: Padding(
            padding: const EdgeInsets.fromLTRB(16, 12, 16, 8),
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                GestureDetector(
                  onTap: onAvatarTap,
                  child: XAvatar(
                    name: tweet.authorName,
                    color: tweet.authorAvatarColor,
                    radius: 20,
                  ),
                ),
                const SizedBox(width: 12),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: <Widget>[
                      Row(
                        children: <Widget>[
                          Flexible(
                            child: GestureDetector(
                              onTap: onAvatarTap,
                              child: Text(
                                tweet.authorName,
                                maxLines: 1,
                                overflow: TextOverflow.ellipsis,
                                style: TextStyle(
                                  fontWeight: FontWeight.w700,
                                  fontSize: 15,
                                  color: primaryText,
                                ),
                              ),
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
                          const SizedBox(width: 4),
                          Flexible(
                            child: Text(
                              '@${tweet.authorHandle} · ${TimeFormatter.relativeShort(tweet.createdAt)}',
                              maxLines: 1,
                              overflow: TextOverflow.ellipsis,
                              style: TextStyle(
                                fontSize: 14,
                                color: secondaryText,
                              ),
                            ),
                          ),
                          if (onMoreTap != null)
                            InkWell(
                              onTap: onMoreTap,
                              borderRadius: BorderRadius.circular(16),
                              child: Padding(
                                padding: const EdgeInsets.all(2),
                                child: Icon(
                                  Icons.more_horiz,
                                  size: 18,
                                  color: secondaryText,
                                ),
                              ),
                            ),
                        ],
                      ),
                      const SizedBox(height: 4),
                      Text(
                        tweet.body,
                        style: TextStyle(
                          fontSize: 15,
                          height: 1.35,
                          color: primaryText,
                        ),
                      ),
                      if (tweet.mediaLabel != null) ...<Widget>[
                        const SizedBox(height: 10),
                        Container(
                          width: double.infinity,
                          padding: const EdgeInsets.symmetric(
                            horizontal: 14,
                            vertical: 22,
                          ),
                          decoration: BoxDecoration(
                            color: isDark
                                ? XColors.darkSurface
                                : XColors.lightSurface,
                            borderRadius: BorderRadius.circular(12),
                            border: Border.all(color: borderColor),
                          ),
                          child: Row(
                            children: <Widget>[
                              Icon(
                                Icons.image_outlined,
                                color: tweet.mediaAccent ?? XColors.xBlue,
                                size: 22,
                              ),
                              const SizedBox(width: 10),
                              Expanded(
                                child: Text(
                                  tweet.mediaLabel!,
                                  style: TextStyle(
                                    fontSize: 13,
                                    fontWeight: FontWeight.w500,
                                    color: secondaryText,
                                  ),
                                ),
                              ),
                            ],
                          ),
                        ),
                      ],
                      const SizedBox(height: 10),
                      Row(
                        mainAxisAlignment: MainAxisAlignment.spaceBetween,
                        children: <Widget>[
                          _ActionButton(
                            icon: Icons.chat_bubble_outline_rounded,
                            label: TimeFormatter.compactCount(tweet.replyCount),
                            color: secondaryText,
                            onTap: onReplyTap,
                          ),
                          _ActionButton(
                            icon: Icons.repeat_rounded,
                            label: TimeFormatter.compactCount(
                              tweet.repostCount,
                            ),
                            color: tweet.isReposted
                                ? XColors.repostGreen
                                : secondaryText,
                            onTap: onRepostTap,
                          ),
                          _ActionButton(
                            icon: tweet.isLiked
                                ? Icons.favorite_rounded
                                : Icons.favorite_border_rounded,
                            label: TimeFormatter.compactCount(tweet.likeCount),
                            color: tweet.isLiked
                                ? XColors.likePink
                                : secondaryText,
                            onTap: onLikeTap,
                          ),
                          _ActionButton(
                            icon: Icons.bar_chart_rounded,
                            label: TimeFormatter.compactCount(tweet.viewCount),
                            color: secondaryText,
                            onTap: onTap,
                          ),
                          Row(
                            mainAxisSize: MainAxisSize.min,
                            children: <Widget>[
                              InkWell(
                                onTap: onBookmarkTap,
                                borderRadius: BorderRadius.circular(16),
                                child: Padding(
                                  padding: const EdgeInsets.all(4),
                                  child: Icon(
                                    tweet.isBookmarked
                                        ? Icons.bookmark_rounded
                                        : Icons.bookmark_border_rounded,
                                    size: 18,
                                    color: tweet.isBookmarked
                                        ? XColors.xBlue
                                        : secondaryText,
                                  ),
                                ),
                              ),
                              const SizedBox(width: 6),
                              InkWell(
                                onTap: onShareTap,
                                borderRadius: BorderRadius.circular(16),
                                child: Padding(
                                  padding: const EdgeInsets.all(4),
                                  child: Icon(
                                    Icons.share_outlined,
                                    size: 17,
                                    color: secondaryText,
                                  ),
                                ),
                              ),
                            ],
                          ),
                        ],
                      ),
                    ],
                  ),
                ),
              ],
            ),
          ),
        ),
        if (showDivider) const XDivider(),
      ],
    );
  }
}

class _ActionButton extends StatelessWidget {
  const _ActionButton({
    required this.icon,
    required this.label,
    required this.color,
    required this.onTap,
  });

  final IconData icon;
  final String label;
  final Color color;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    return InkWell(
      onTap: onTap,
      borderRadius: BorderRadius.circular(16),
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: 4, vertical: 4),
        child: Row(
          mainAxisSize: MainAxisSize.min,
          children: <Widget>[
            Icon(icon, size: 18, color: color),
            if (label.isNotEmpty) ...<Widget>[
              const SizedBox(width: 4),
              Text(label, style: TextStyle(fontSize: 12.5, color: color)),
            ],
          ],
        ),
      ),
    );
  }
}
