import { CONFIG } from "../config.js";
import { TweetService } from "../services/tweet-service.js";
import { State } from "../state.js";
import { el } from "../utils/dom.js";
import { Icons } from "../utils/icons.js";
import { createAvatar } from "./tweet-card.js";
import { showToast } from "./toast.js";

export function createComposeBox({ onSuccess = null, placeholder = "What is happening?!" } = {}) {
  const user = State.user;
  const textarea = el("textarea", {
    className: "compose-textarea",
    maxLength: String(CONFIG.MAX_TWEET_LENGTH),
    placeholder,
    "aria-label": "Compose post",
  });
  const counter = el("span", { className: "char-counter", textContent: `${CONFIG.MAX_TWEET_LENGTH}` });
  const errorEl = el("div", { className: "form-error", style: "margin-top:6px; display:none;" });
  const submitBtn = el("button", {
    className: "btn-primary",
    textContent: "Post",
    disabled: true,
  });

  let submitting = false;

  const updateControls = () => {
    const len = textarea.value.length;
    const rem = CONFIG.MAX_TWEET_LENGTH - len;
    counter.textContent = String(rem);
    counter.className = `char-counter ${rem < 0 ? "over" : rem <= 20 ? "warn" : ""}`;
    submitBtn.disabled = submitting || textarea.value.trim().length === 0 || len > CONFIG.MAX_TWEET_LENGTH;
  };

  textarea.addEventListener("input", () => {
    errorEl.style.display = "none";
    updateControls();
  });

  submitBtn.addEventListener("click", async () => {
    const body = textarea.value.trim();
    if (!body || submitting) return;
    submitting = true;
    errorEl.style.display = "none";
    submitBtn.textContent = "Posting...";
    updateControls();
    try {
      const res = await TweetService.create(body);
      textarea.value = "";
      if (res.tweet) {
        State.prependTweetIfMissing(res.tweet);
      }
      State.refreshSidebarData();
      onSuccess?.();
    } catch (err) {
      errorEl.textContent = err.message || "Failed to publish post. Draft preserved.";
      errorEl.style.display = "block";
    } finally {
      submitting = false;
      submitBtn.textContent = "Post";
      updateControls();
    }
  });

  return el("div", { className: "compose-box" }, [
    createAvatar(user?.display_name || "X", user?.handle || "x"),
    el("div", { className: "compose-main" }, [
      textarea,
      errorEl,
      el("div", { className: "compose-toolbar" }, [
        el("div", { className: "compose-tools" }, [
          el(
            "button",
            {
              className: "icon-btn icon-btn-muted",
              title: "Media upload not yet supported by backend",
              "aria-label": "Media upload unavailable",
              onClick: () => showToast("Media upload is not yet supported by the C++ backend."),
            },
            [Icons.image()]
          ),
        ]),
        el("div", { className: "compose-right" }, [counter, submitBtn]),
      ]),
    ]),
  ]);
}
