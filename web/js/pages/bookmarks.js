import { createTweetCard } from "../components/tweet-card.js";
import { State } from "../state.js";
import { el } from "../utils/dom.js";

export function renderBookmarksPage(navigate) {
  const wrap = el("div");
  wrap.appendChild(
    el("header", { className: "sticky-header" }, [
      el("div", { className: "page-title-bar" }, [
        el("div", {}, [
          el("h1", { className: "page-title", textContent: "Bookmarks" }),
          el("div", { className: "page-subtitle", textContent: `@${State.user?.handle || ""}` }),
        ]),
      ]),
    ])
  );

  if (State.bookmarks.length === 0) {
    wrap.appendChild(
      el("div", { className: "empty-state" }, [
        el("h2", { style: "font-size:22px; font-weight:800; color:var(--text-primary); margin-bottom:6px;", textContent: "Save posts for later" }),
        el("p", { textContent: "Bookmark posts to easily find them again in the future." }),
      ])
    );
    return wrap;
  }

  for (const tw of State.bookmarks) {
    wrap.appendChild(createTweetCard(tw, navigate));
  }
  return wrap;
}
