import { Storage } from "./core/storage.js";
import { TweetService } from "./services/tweet-service.js";
import { SearchService } from "./services/search-service.js";
import { NotificationService } from "./services/notification-service.js";
import { UserService } from "./services/user-service.js";
import { MessageService } from "./services/message-service.js";

const listeners = new Set();

export const State = {
  theme: Storage.getTheme(),
  user: null,
  wsStatus: "disconnected",
  forYouTweets: [],
  forYouTotal: 0,
  followingTweets: [],
  followingTotal: 0,
  bookmarks: [],
  trends: [],
  recommendations: [],
  notifications: [],
  conversations: [],
  messagesByConv: {},
  feedLoading: false,
  feedError: null,
  sessionEpoch: 0,

  subscribe(fn) {
    listeners.add(fn);
    return () => listeners.delete(fn);
  },

  notify() {
    for (const fn of listeners) fn(this);
  },

  setTheme(theme) {
    this.theme = theme === "light" ? "light" : "dark";
    document.documentElement.setAttribute("data-theme", this.theme);
    Storage.setTheme(this.theme);
    this.notify();
  },

  toggleTheme() {
    this.setTheme(this.theme === "dark" ? "light" : "dark");
  },

  setUser(user) {
    this.user = user;
    this.notify();
  },

  clearSessionData() {
    this.sessionEpoch++;
    this.user = null;
    this.forYouTweets = [];
    this.forYouTotal = 0;
    this.followingTweets = [];
    this.followingTotal = 0;
    this.bookmarks = [];
    this.notifications = [];
    this.conversations = [];
    this.messagesByConv = {};
    this.recommendations = [];
    this.feedError = null;
    this.notify();
  },

  async loadInitialData() {
    const epoch = this.sessionEpoch;
    await Promise.all([
      this.refreshFeeds(),
      this.refreshSidebarData(),
      this.refreshNotifications(),
      this.refreshBookmarks(),
      this.refreshConversations(),
    ]);
    if (epoch === this.sessionEpoch) this.notify();
  },

  async refreshFeeds() {
    const epoch = this.sessionEpoch;
    this.feedLoading = this.forYouTweets.length === 0;
    this.feedError = null;
    this.notify();
    try {
      const [fy, fl] = await Promise.all([
        TweetService.getForYou(0),
        TweetService.getFollowing(0),
      ]);
      if (epoch !== this.sessionEpoch) return;
      this.forYouTweets = fy.tweets || [];
      this.forYouTotal = fy.total ?? this.forYouTweets.length;
      this.followingTweets = fl.tweets || [];
      this.followingTotal = fl.total ?? this.followingTweets.length;
      this.feedLoading = false;
      this.notify();
    } catch (err) {
      if (epoch !== this.sessionEpoch) return;
      this.feedLoading = false;
      this.feedError = err.message || "Failed to load feeds.";
      this.notify();
    }
  },

  async loadMoreForYou() {
    if (this.forYouTweets.length >= this.forYouTotal) return;
    const res = await TweetService.getForYou(this.forYouTweets.length);
    const seen = new Set(this.forYouTweets.map((t) => t.id));
    this.forYouTweets = [
      ...this.forYouTweets,
      ...(res.tweets || []).filter((t) => !seen.has(t.id)),
    ];
    this.forYouTotal = res.total ?? this.forYouTweets.length;
    this.notify();
  },

  async loadMoreFollowing() {
    if (this.followingTweets.length >= this.followingTotal) return;
    const res = await TweetService.getFollowing(this.followingTweets.length);
    const seen = new Set(this.followingTweets.map((t) => t.id));
    this.followingTweets = [
      ...this.followingTweets,
      ...(res.tweets || []).filter((t) => !seen.has(t.id)),
    ];
    this.followingTotal = res.total ?? this.followingTweets.length;
    this.notify();
  },

  async refreshSidebarData() {
    try {
      const [tr, rec] = await Promise.all([
        SearchService.getTrending(),
        UserService.getRecommendations(),
      ]);
      this.trends = tr.trends || [];
      this.recommendations = rec.recommendations || [];
      this.notify();
    } catch {
      // Ignore secondary sidebar load errors
    }
  },

  async refreshNotifications() {
    try {
      const res = await NotificationService.list();
      this.notifications = res.notifications || [];
      this.notify();
    } catch {}
  },

  async refreshBookmarks() {
    try {
      const res = await TweetService.getBookmarks();
      this.bookmarks = res.bookmarks || [];
      this.notify();
    } catch {}
  },

  async refreshConversations() {
    try {
      const res = await MessageService.listConversations();
      this.conversations = res.conversations || [];
      this.notify();
    } catch {}
  },

  prependTweetIfMissing(tweet) {
    if (!tweet || this.forYouTweets.some((t) => t.id === tweet.id)) return;
    this.forYouTweets = [tweet, ...this.forYouTweets];
    this.forYouTotal += 1;
    if (this.user && tweet.author_id === this.user.id) {
      if (!this.followingTweets.some((t) => t.id === tweet.id)) {
        this.followingTweets = [tweet, ...this.followingTweets];
        this.followingTotal += 1;
      }
    }
    this.notify();
  },

  removeTweetEverywhere(tweetId) {
    const idNum = Number(tweetId);
    this.forYouTweets = this.forYouTweets.filter((t) => t.id !== idNum);
    this.followingTweets = this.followingTweets.filter((t) => t.id !== idNum);
    this.bookmarks = this.bookmarks.filter((t) => t.id !== idNum);
    this.notify();
  },

  updateTweetEverywhere(updated) {
    const patch = (list) => list.map((t) => (t.id === updated.id ? updated : t));
    this.forYouTweets = patch(this.forYouTweets);
    this.followingTweets = patch(this.followingTweets);
    this.bookmarks = patch(this.bookmarks);
    this.notify();
  },

  handleWsEvent(msg) {
    switch (msg.event) {
      case "tweet_created":
        if (msg.tweet) {
          this.prependTweetIfMissing(msg.tweet);
          this.refreshSidebarData();
        }
        break;
      case "tweet_deleted":
        if (msg.tweet_id) this.removeTweetEverywhere(msg.tweet_id);
        break;
      case "like_changed":
        this.forYouTweets = this.forYouTweets.map((t) =>
          t.id === msg.tweet_id ? { ...t, like_count: msg.like_count } : t
        );
        this.followingTweets = this.followingTweets.map((t) =>
          t.id === msg.tweet_id ? { ...t, like_count: msg.like_count } : t
        );
        this.notify();
        break;
      case "reply_added":
        this.forYouTweets = this.forYouTweets.map((t) =>
          t.id === msg.tweet_id ? { ...t, reply_count: t.reply_count + 1 } : t
        );
        this.notify();
        break;
      case "notification_created":
        this.refreshNotifications();
        break;
      case "message_created": {
        const cid = String(msg.conversation_id || "");
        if (!cid) break;
        const list = this.messagesByConv[cid] || [];
        const dup = list.some(
          (m) =>
            m.sender_id === msg.sender_id &&
            m.body === msg.body &&
            m.sent_at_ms === msg.sent_at_ms
        );
        if (!dup) {
          this.messagesByConv[cid] = [
            ...list,
            {
              id: `ws_${msg.sent_at_ms}`,
              sender_id: msg.sender_id,
              body: msg.body,
              sent_at_ms: msg.sent_at_ms,
              delivered: true,
            },
          ];
          this.notify();
        }
        break;
      }
    }
  },
};
