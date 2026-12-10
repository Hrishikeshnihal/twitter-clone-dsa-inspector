import { createAvatar } from "../components/tweet-card.js";
import { NotificationService } from "../services/notification-service.js";
import { State } from "../state.js";
import { el } from "../utils/dom.js";
import { formatRelativeTime } from "../utils/format.js";
import { Icons } from "../utils/icons.js";

let notifTab = "all";

export function renderNotificationsPage(navigate) {
  const wrap = el("div");
  const unread = State.notifications.filter((n) => !n.is_read).length;

  wrap.appendChild(
    el("header", { className: "sticky-header" }, [
      el("div", { className: "page-title-bar" }, [
        el("h1", { className: "page-title", textContent: "Notifications" }),
        unread > 0
          ? el("button", {
              className: "btn-outline",
              textContent: "Mark all read",
              onClick: async () => {
                await NotificationService.markAllRead();
                await State.refreshNotifications();
              },
            })
          : null,
      ]),
      el("div", { className: "tab-row" }, [
        el("button", {
          className: `tab-btn ${notifTab === "all" ? "active" : ""}`,
          textContent: "All",
          onClick: () => {
            notifTab = "all";
            State.notify();
          },
        }),
        el("button", {
          className: `tab-btn ${notifTab === "mentions" ? "active" : ""}`,
          textContent: "Mentions",
          onClick: () => {
            notifTab = "mentions";
            State.notify();
          },
        }),
      ]),
    ])
  );

  const items =
    notifTab === "mentions"
      ? State.notifications.filter((n) => n.is_mention)
      : State.notifications;

  if (items.length === 0) {
    wrap.appendChild(el("div", { className: "empty-state", textContent: "Nothing to see here — yet." }));
    return wrap;
  }

  for (const n of items) {
    const verb =
      n.kind === 1
        ? "followed you"
        : n.kind === 2
        ? "replied to you"
        : n.kind === 3
        ? "reposted your post"
        : "liked your post";

    const icon =
      n.kind === 1
        ? Icons.profile(true)
        : n.kind === 2
        ? Icons.reply()
        : n.kind === 3
        ? Icons.repost()
        : Icons.like(true);

    wrap.appendChild(
      el(
        "div",
        {
          className: `tweet-card ${n.is_read ? "" : "unread-notif"}`,
          onClick: async () => {
            if (!n.is_read) {
              await NotificationService.markRead(n.id);
              await State.refreshNotifications();
            }
            if (n.target_tweet_id > 0) {
              navigate(`#/tweet/${n.target_tweet_id}`);
            } else {
              navigate(`#/profile/${n.actor_handle}`);
            }
          },
        },
        [
          el("div", { style: "width:40px; display:flex; justify-content:flex-end; padding-top:4px; color:var(--x-blue);" }, [
            icon,
          ]),
          el("div", { className: "tweet-main" }, [
            createAvatar(n.actor_handle, n.actor_handle, "avatar-sm"),
            el("div", { style: "margin-top:6px; font-size:15px;" }, [
              el("strong", { textContent: `@${n.actor_handle}` }),
              el("span", { textContent: ` ${verb} · ${formatRelativeTime(n.created_at_ms)}` }),
            ]),
            n.excerpt
              ? el("div", { className: "tweet-handle", style: "margin-top:4px;", textContent: n.excerpt })
              : null,
          ]),
        ]
      )
    );
  }

  return wrap;
}
