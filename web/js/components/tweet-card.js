import { State } from "../state.js";
import { TweetService } from "../services/tweet-service.js";
import { el } from "../utils/dom.js";
import { colorForHandle, compactCount, formatRelativeTime, initialsForName } from "../utils/format.js";
import { Icons } from "../utils/icons.js";
import { openDropdown } from "./dropdown.js";
import { showToast } from "./toast.js";

export function createAvatar(name, handle, extraClass = "") {
  return el("div", {
    className: `avatar ${extraClass}`.trim(),
    style: `background:${colorForHandle(handle)};`,
    textContent: initialsForName(name || handle),
  });
}

export function createTweetCard(tweet, navigate) {
  const isOwner = State.user && State.user.id === tweet.author_id;

  const card = el(
    "article",
    {
      className: "tweet-card",
      tabIndex: "0",
      onClick: () => navigate(`#/tweet/${tweet.id}`),
    },
    [
      el(
        "div",
        {
          onClick: (e) => {
            e.stopPropagation();
            navigate(`#/profile/${tweet.author_handle}`);
          },
        },
        [createAvatar(tweet.author_name, tweet.author_handle)]
      ),
      el("div", { className: "tweet-main" }, [
        el("div", { className: "tweet-header" }, [
          el(
            "div",
            {
              className: "tweet-author-line",
              onClick: (e) => {
                e.stopPropagation();
                navigate(`#/profile/${tweet.author_handle}`);
              },
            },
            [
              el("span", { className: "tweet-name", textContent: tweet.author_name || tweet.author_handle }),
              tweet.author_verified ? Icons.verified() : null,
              el("span", { className: "tweet-handle", textContent: `@${tweet.author_handle}` }),
              el("span", { className: "tweet-time", textContent: `· ${formatRelativeTime(tweet.created_at_ms)}` }),
            ]
          ),
          el(
            "button",
            {
              className: "icon-btn icon-btn-muted",
              "aria-label": "Post options",
              onClick: (e) => {
                e.stopPropagation();
                const items = [
                  {
                    label: `View @${tweet.author_handle}`,
                    onClick: () => navigate(`#/profile/${tweet.author_handle}`),
                  },
                ];
                if (isOwner) {
                  items.unshift({
                    label: "Delete post",
                    danger: true,
                    onClick: async () => {
                      try {
                        await TweetService.remove(tweet.id);
                        State.removeTweetEverywhere(tweet.id);
                        showToast("Post deleted", "Undo", async () => {
                          try {
                            const res = await TweetService.undoDelete();
                            if (res.tweet) State.prependTweetIfMissing(res.tweet);
                          } catch (err) {
                            showToast(err.message || "Undo unavailable");
                          }
                        });
                      } catch (err) {
                        showToast(err.message || "Failed to delete post");
                      }
                    },
                  });
                }
                openDropdown(e.currentTarget, items);
              },
            },
            [Icons.dots()]
          ),
        ]),
        el("div", { className: "tweet-body", textContent: tweet.body }),
        el("div", { className: "tweet-actions" }, [
          el(
            "button",
            {
              className: "action-btn reply",
              "aria-label": "Reply",
              onClick: (e) => {
                e.stopPropagation();
                navigate(`#/tweet/${tweet.id}`);
              },
            },
            [Icons.reply(), compactCount(tweet.reply_count)]
          ),
          el(
            "button",
            {
              className: `action-btn repost ${tweet.is_reposted ? "active" : ""}`,
              "aria-label": "Repost",
              onClick: async (e) => {
                e.stopPropagation();
                const prev = { ...tweet };
                State.updateTweetEverywhere({
                  ...tweet,
                  is_reposted: !tweet.is_reposted,
                  repost_count: Math.max(0, tweet.repost_count + (tweet.is_reposted ? -1 : 1)),
                });
                try {
                  const res = await TweetService.toggleRepost(prev);
                  if (res.tweet) State.updateTweetEverywhere(res.tweet);
                } catch (err) {
                  State.updateTweetEverywhere(prev);
                  showToast(err.message || "Repost failed");
                }
              },
            },
            [Icons.repost(), compactCount(tweet.repost_count)]
          ),
          el(
            "button",
            {
              className: `action-btn like ${tweet.is_liked ? "active" : ""}`,
              "aria-label": "Like",
              onClick: async (e) => {
                e.stopPropagation();
                const prev = { ...tweet };
                State.updateTweetEverywhere({
                  ...tweet,
                  is_liked: !tweet.is_liked,
                  like_count: Math.max(0, tweet.like_count + (tweet.is_liked ? -1 : 1)),
                });
                try {
                  const res = await TweetService.toggleLike(prev);
                  if (res.tweet) State.updateTweetEverywhere(res.tweet);
                } catch (err) {
                  State.updateTweetEverywhere(prev);
                  showToast(err.message || "Like failed");
                }
              },
            },
            [Icons.like(tweet.is_liked), compactCount(tweet.like_count)]
          ),
          el("span", { className: "action-btn" }, [Icons.views(), compactCount(tweet.view_count)]),
          el("div", { style: "display:flex; gap:2px;" }, [
            el(
              "button",
              {
                className: `action-btn bookmark ${tweet.is_bookmarked ? "active" : ""}`,
                "aria-label": "Bookmark",
                onClick: async (e) => {
                  e.stopPropagation();
                  const prev = { ...tweet };
                  State.updateTweetEverywhere({ ...tweet, is_bookmarked: !tweet.is_bookmarked });
                  try {
                    const res = await TweetService.toggleBookmark(prev);
                    if (res.tweet) State.updateTweetEverywhere(res.tweet);
                    State.refreshBookmarks();
                  } catch (err) {
                    State.updateTweetEverywhere(prev);
                    showToast(err.message || "Bookmark failed");
                  }
                },
              },
              [Icons.bookmarkSm(tweet.is_bookmarked)]
            ),
            el(
              "button",
              {
                className: "action-btn share",
                "aria-label": "Copy link",
                onClick: async (e) => {
                  e.stopPropagation();
                  const link = `${window.location.origin}/#/tweet/${tweet.id}`;
                  try {
                    await navigator.clipboard.writeText(link);
                  } catch {}
                  showToast("Copied post link");
                },
              },
              [Icons.share()]
            ),
          ]),
        ]),
      ]),
    ]
  );

  return card;
}
