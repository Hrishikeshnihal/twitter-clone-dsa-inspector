import { createComposeBox } from "../components/compose-box.js";
import { createTweetCard } from "../components/tweet-card.js";
import { State } from "../state.js";
import { el } from "../utils/dom.js";

let activeTab = "for-you";

export function renderHomePage(navigate) {
  const container = el("div");

  const header = el("header", { className: "sticky-header" }, [
    el("div", { className: "tab-row" }, [
      el("button", {
        className: `tab-btn ${activeTab === "for-you" ? "active" : ""}`,
        textContent: "For you",
        onClick: () => {
          activeTab = "for-you";
          State.notify();
        },
      }),
      el("button", {
        className: `tab-btn ${activeTab === "following" ? "active" : ""}`,
        textContent: "Following",
        onClick: () => {
          activeTab = "following";
          State.notify();
        },
      }),
    ]),
  ]);

  container.appendChild(header);
  container.appendChild(createComposeBox());

  const tweets = activeTab === "for-you" ? State.forYouTweets : State.followingTweets;
  const total = activeTab === "for-you" ? State.forYouTotal : State.followingTotal;

  if (State.feedLoading && tweets.length === 0) {
    container.appendChild(el("div", { className: "loading-state", textContent: "Loading timeline..." }));
    return container;
  }

  if (State.feedError && tweets.length === 0) {
    container.appendChild(
      el("div", { className: "error-state" }, [
        el("p", { textContent: State.feedError }),
        el("button", {
          className: "btn-primary",
          style: "margin-top:12px;",
          textContent: "Retry",
          onClick: () => State.refreshFeeds(),
        }),
      ])
    );
    return container;
  }

  if (tweets.length === 0) {
    container.appendChild(
      el("div", {
        className: "empty-state",
        textContent:
          activeTab === "for-you"
            ? "No posts yet. Publish the first post above!"
            : "Follow accounts to see their posts in Following.",
      })
    );
    return container;
  }

  for (const tw of tweets) {
    container.appendChild(createTweetCard(tw, navigate));
  }

  if (tweets.length < total) {
    container.appendChild(
      el("div", { style: "padding:16px; text-align:center;" }, [
        el("button", {
          className: "btn-outline",
          textContent: "Load more posts",
          onClick: () =>
            activeTab === "for-you" ? State.loadMoreForYou() : State.loadMoreFollowing(),
        }),
      ])
    );
  }

  return container;
}
