import { createAvatar, createTweetCard } from "../components/tweet-card.js";
import { showToast } from "../components/toast.js";
import { TweetService } from "../services/tweet-service.js";
import { State } from "../state.js";
import { clearEl, el } from "../utils/dom.js";
import { formatRelativeTime } from "../utils/format.js";
import { Icons } from "../utils/icons.js";

export function renderTweetDetailPage(tweetId, navigate) {
  const wrap = el("div");
  wrap.appendChild(
    el("header", { className: "sticky-header" }, [
      el("div", { className: "page-title-bar", style: "justify-content:flex-start; gap:18px;" }, [
        el(
          "button",
          {
            className: "icon-btn icon-btn-muted",
            "aria-label": "Back",
            onClick: () => window.history.back(),
          },
          [Icons.back()]
        ),
        el("h1", { className: "page-title", textContent: "Post" }),
      ]),
    ])
  );

  const bodyArea = el("div", {}, [
    el("div", { className: "loading-state", textContent: "Loading post..." }),
  ]);
  wrap.appendChild(bodyArea);

  (async () => {
    try {
      const [twRes, repRes] = await Promise.all([
        TweetService.getById(tweetId),
        TweetService.getReplies(tweetId),
      ]);
      const tweet = twRes.tweet;
      const replies = repRes.replies || [];
      clearEl(bodyArea);

      bodyArea.appendChild(createTweetCard(tweet, navigate));

      // Reply composer
      const replyIn = el("input", {
        className: "chat-input",
        maxLength: "280",
        placeholder: "Post your reply",
        "aria-label": "Post your reply",
      });
      const replyBtn = el("button", {
        className: "btn-primary",
        textContent: "Reply",
        disabled: true,
      });
      replyIn.addEventListener("input", () => {
        replyBtn.disabled = replyIn.value.trim().length === 0;
      });
      const sendReply = async () => {
        const text = replyIn.value.trim();
        if (!text) return;
        replyBtn.disabled = true;
        try {
          await TweetService.addReply(tweetId, text);
          replyIn.value = "";
          showToast("Reply posted");
          const updated = await TweetService.getReplies(tweetId);
          renderRepliesList(updated.replies || []);
        } catch (err) {
          showToast(err.message || "Failed to post reply");
          replyBtn.disabled = false;
        }
      };
      replyBtn.addEventListener("click", sendReply);
      replyIn.addEventListener("keydown", (e) => {
        if (e.key === "Enter") sendReply();
      });

      bodyArea.appendChild(
        el("div", { className: "compose-box", style: "align-items:center;" }, [
          createAvatar(State.user?.display_name || "X", State.user?.handle || "x"),
          replyIn,
          replyBtn,
        ])
      );

      const repliesContainer = el("div");
      bodyArea.appendChild(repliesContainer);

      const renderRepliesList = (list) => {
        clearEl(repliesContainer);
        if (list.length === 0) {
          repliesContainer.appendChild(
            el("div", { className: "empty-state", textContent: "No replies yet. Be the first to reply." })
          );
          return;
        }
        for (const r of list) {
          const displayName =
            r.author_display_name ||
            (r.author_handle === State.user?.handle ? State.user.display_name : `@${r.author_handle}`);
          repliesContainer.appendChild(
            el("div", { className: "tweet-card" }, [
              createAvatar(displayName, r.author_handle),
              el("div", { className: "tweet-main" }, [
                el("div", { className: "tweet-author-line" }, [
                  el("span", {
                    className: "tweet-name",
                    textContent: displayName,
                    onClick: () => navigate(`#/profile/${r.author_handle}`),
                  }),
                  el("span", { className: "tweet-handle", textContent: `@${r.author_handle}` }),
                  el("span", { className: "tweet-time", textContent: `· ${formatRelativeTime(r.created_at_ms)}` }),
                ]),
                el("div", { className: "tweet-body", textContent: r.body }),
              ]),
            ])
          );
        }
      };

      renderRepliesList(replies);
    } catch (err) {
      clearEl(bodyArea);
      bodyArea.appendChild(
        el("div", { className: "error-state", textContent: err.message || "Failed to load post." })
      );
    }
  })();

  return wrap;
}
