import { SearchService } from "../services/search-service.js";
import { UserService } from "../services/user-service.js";
import { State } from "../state.js";
import { clearEl, el } from "../utils/dom.js";
import { Icons } from "../utils/icons.js";
import { createAvatar } from "./tweet-card.js";
import { showToast } from "./toast.js";

export function createRightSidebar(navigate) {
  const input = el("input", {
    className: "search-pill-input",
    type: "search",
    placeholder: "Search",
    "aria-label": "Search X",
  });
  const suggestBox = el("div", {
    className: "side-card",
    style: "display:none; position:absolute; top:48px; left:0; right:0; z-index:30;",
  });

  let debounceTimer = null;
  let seq = 0;

  input.addEventListener("input", () => {
    clearTimeout(debounceTimer);
    const q = input.value.trim();
    if (!q) {
      ++seq;
      suggestBox.style.display = "none";
      clearEl(suggestBox);
      return;
    }
    const currentSeq = ++seq;
    debounceTimer = setTimeout(async () => {
      try {
        const res = await SearchService.getSuggestions(q);
        if (currentSeq !== seq) return;
        const list = res.suggestions || [];
        clearEl(suggestBox);
        if (list.length === 0) {
          suggestBox.style.display = "none";
          return;
        }
        for (const h of list) {
          suggestBox.appendChild(
            el(
              "div",
              {
                className: "trend-row",
                onClick: () => {
                  suggestBox.style.display = "none";
                  navigate(`#/profile/${h}`);
                },
              },
              [el("span", { textContent: `@${h}`, style: "font-weight:700;" })]
            )
          );
        }
        suggestBox.style.display = "block";
      } catch {}
    }, 260);
  });

  input.addEventListener("keydown", (e) => {
    if (e.key === "Enter" && input.value.trim()) {
      suggestBox.style.display = "none";
      navigate(`#/explore?q=${encodeURIComponent(input.value.trim())}`);
    }
  });

  const trendsCard = el("section", { className: "side-card" }, [
    el("h2", { className: "side-card-title", textContent: "What's happening" }),
    ...(State.trends.length === 0
      ? [el("div", { className: "trend-row" }, [el("span", { className: "trend-meta", textContent: "No hashtags trending yet." })])]
      : State.trends.slice(0, 5).map((tr) =>
          el(
            "div",
            {
              className: "trend-row",
              onClick: () => navigate(`#/explore?q=${encodeURIComponent(`#${tr.tag}`)}`),
            },
            [
              el("div", {}, [
                el("div", { className: "trend-meta", textContent: "Trending in Technology" }),
                el("div", { className: "trend-tag", textContent: `#${tr.tag}` }),
                el("div", { className: "trend-meta", textContent: `${tr.count} posts` }),
              ]),
            ]
          )
        )),
  ]);

  const whoCard = el("section", { className: "side-card" }, [
    el("h2", { className: "side-card-title", textContent: "Who to follow" }),
    ...(State.recommendations.length === 0
      ? [el("div", { className: "suggest-row" }, [el("span", { className: "trend-meta", textContent: "No recommendations available." })])]
      : State.recommendations.slice(0, 4).map((rec) =>
          el("div", { className: "suggest-row", onClick: () => navigate(`#/profile/${rec.handle}`) }, [
            el("div", { style: "display:flex; align-items:center; gap:10px; min-width:0;" }, [
              createAvatar(rec.display_name, rec.handle),
              el("div", { style: "min-width:0;" }, [
                el("div", { className: "account-pill-name", textContent: rec.display_name }),
                el("div", { className: "account-pill-handle", textContent: `@${rec.handle}` }),
              ]),
            ]),
            el("button", {
              className: "btn-inverted",
              textContent: "Follow",
              onClick: async (e) => {
                e.stopPropagation();
                try {
                  await UserService.toggleFollow(rec.handle, false);
                  await Promise.all([State.refreshFeeds(), State.refreshSidebarData()]);
                  showToast(`Followed @${rec.handle}`);
                } catch (err) {
                  showToast(err.message || "Follow failed");
                }
              },
            }),
          ])
        )),
  ]);

  return el("aside", { className: "right-sidebar" }, [
    el("div", { className: "right-sticky" }, [
      el("div", { className: "search-pill-wrap" }, [
        el("span", { className: "search-pill-icon" }, [Icons.explore()]),
        input,
        suggestBox,
      ]),
      trendsCard,
      whoCard,
    ]),
  ]);
}
