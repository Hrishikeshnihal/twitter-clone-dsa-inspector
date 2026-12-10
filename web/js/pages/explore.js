import { createAvatar, createTweetCard } from "../components/tweet-card.js";
import { SearchService } from "../services/search-service.js";
import { State } from "../state.js";
import { clearEl, el } from "../utils/dom.js";
import { Icons } from "../utils/icons.js";

export function renderExplorePage(initialQuery = "", navigate) {
  const wrap = el("div");
  const input = el("input", {
    className: "search-pill-input",
    type: "search",
    placeholder: "Search X",
    value: initialQuery,
    "aria-label": "Search posts and users",
  });

  const resultsBox = el("div");
  let debounceTimer = null;
  let seq = 0;

  const runSearch = async (raw) => {
    const q = raw.trim();
    if (!q) {
      renderDefaultExplore();
      return;
    }
    const mySeq = ++seq;
    clearEl(resultsBox);
    resultsBox.appendChild(el("div", { className: "loading-state", textContent: "Searching..." }));
    try {
      const [twRes, usrRes, sugRes] = await Promise.all([
        SearchService.searchTweets(q),
        SearchService.searchUserExact(q.replace(/^@/, "")),
        SearchService.getSuggestions(q.replace(/^@/, "")),
      ]);
      if (mySeq !== seq) return;
      clearEl(resultsBox);
      const tweets = twRes.tweets || [];
      const user = usrRes.found ? usrRes.user : null;
      const suggestions = (!user && Array.isArray(sugRes.suggestions)) ? sugRes.suggestions : [];

      if (!user && suggestions.length === 0 && tweets.length === 0) {
        resultsBox.appendChild(
          el("div", { className: "empty-state", textContent: `No results for "${q}"` })
        );
        return;
      }
      if (user) {
        resultsBox.appendChild(
          el(
            "div",
            {
              className: "suggest-row",
              style: "border-bottom:1px solid var(--border);",
              onClick: () => navigate(`#/profile/${user.handle}`),
            },
            [
              el("div", { style: "display:flex; align-items:center; gap:10px;" }, [
                createAvatar(user.display_name, user.handle),
                el("div", {}, [
                  el("div", { className: "tweet-name", textContent: user.display_name }),
                  el("div", { className: "tweet-handle", textContent: `@${user.handle}` }),
                ]),
              ]),
            ]
          )
        );
      } else {
        for (const h of suggestions) {
          resultsBox.appendChild(
            el(
              "div",
              {
                className: "suggest-row",
                style: "border-bottom:1px solid var(--border);",
                onClick: () => navigate(`#/profile/${h}`),
              },
              [
                el("div", { style: "display:flex; align-items:center; gap:10px;" }, [
                  createAvatar(h, h),
                  el("div", { className: "tweet-name", textContent: `@${h}` }),
                ]),
              ]
            )
          );
        }
      }
      for (const t of tweets) {
        resultsBox.appendChild(createTweetCard(t, navigate));
      }
    } catch (err) {
      if (mySeq !== seq) return;
      clearEl(resultsBox);
      resultsBox.appendChild(
        el("div", { className: "error-state", textContent: err.message || "Search failed." })
      );
    }
  };

  const renderDefaultExplore = () => {
    clearEl(resultsBox);
    if (State.trends.length === 0) {
      resultsBox.appendChild(
        el("div", { className: "empty-state", textContent: "No trending hashtags yet." })
      );
      return;
    }
    for (const tr of State.trends) {
      resultsBox.appendChild(
        el(
          "div",
          {
            className: "trend-row",
            style: "border-bottom:1px solid var(--border);",
            onClick: () => {
              input.value = `#${tr.tag}`;
              runSearch(`#${tr.tag}`);
            },
          },
          [
            el("div", {}, [
              el("div", { className: "trend-meta", textContent: "Trending in Technology" }),
              el("div", { className: "trend-tag", textContent: `#${tr.tag}` }),
              el("div", { className: "trend-meta", textContent: `${tr.count} posts` }),
            ]),
          ]
        )
      );
    }
  };

  input.addEventListener("input", () => {
    clearTimeout(debounceTimer);
    if (!input.value.trim()) {
      ++seq;
      renderDefaultExplore();
      return;
    }
    debounceTimer = setTimeout(() => runSearch(input.value), 300);
  });

  input.addEventListener("keydown", (e) => {
    if (e.key === "Enter") {
      clearTimeout(debounceTimer);
      runSearch(input.value);
    }
  });

  wrap.appendChild(
    el("header", { className: "sticky-header" }, [
      el("div", { className: "page-title-bar" }, [
        el("div", { className: "search-pill-wrap", style: "flex:1;" }, [
          el("span", { className: "search-pill-icon" }, [Icons.explore()]),
          input,
        ]),
      ]),
    ])
  );
  wrap.appendChild(resultsBox);

  if (initialQuery) {
    runSearch(initialQuery);
  } else {
    renderDefaultExplore();
  }

  return wrap;
}
