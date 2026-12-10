import { AuthService } from "../services/auth-service.js";
import { State } from "../state.js";
import { el } from "../utils/dom.js";
import { Icons } from "../utils/icons.js";
import { createComposeBox } from "./compose-box.js";
import { openDropdown } from "./dropdown.js";
import { closeModal, openModal } from "./modal.js";
import { createAvatar } from "./tweet-card.js";

export function createLeftSidebar(currentPath, navigate, onLogout) {
  const user = State.user;
  const unread = State.notifications.filter((n) => !n.is_read).length;

  const navItems = [
    { key: "home", label: "Home", href: "#/home", icon: Icons.home(currentPath === "#/home") },
    { key: "explore", label: "Explore", href: "#/explore", icon: Icons.explore() },
    {
      key: "notifications",
      label: "Notifications",
      href: "#/notifications",
      icon: Icons.notifications(currentPath === "#/notifications"),
      badge: unread,
    },
    { key: "messages", label: "Messages", href: "#/messages", icon: Icons.messages(currentPath === "#/messages") },
    { key: "bookmarks", label: "Bookmarks", href: "#/bookmarks", icon: Icons.bookmarks(currentPath === "#/bookmarks") },
    {
      key: "profile",
      label: "Profile",
      href: `#/profile/${user?.handle || ""}`,
      icon: Icons.profile(currentPath.startsWith("#/profile")),
    },
  ];

  const moreBtn = el(
    "button",
    {
      className: `nav-item ${currentPath === "#/settings" ? "active" : ""}`,
      onClick: (e) => {
        e.stopPropagation();
        openDropdown(e.currentTarget, [
          { label: "Settings and privacy", onClick: () => navigate("#/settings") },
          {
            label: State.theme === "dark" ? "Switch to Light mode" : "Switch to OLED Dark mode",
            onClick: () => State.toggleTheme(),
          },
        ]);
      },
    },
    [Icons.more(), el("span", { className: "nav-label", textContent: "More" })]
  );

  const sidebar = el("aside", { className: "left-sidebar", "aria-label": "Primary navigation" }, [
    el("div", {}, [
      el(
        "button",
        {
          className: "nav-logo-btn",
          "aria-label": "Home",
          onClick: () => navigate("#/home"),
        },
        [Icons.xLogo(28)]
      ),
      el(
        "nav",
        { className: "nav-list" },
        [
          ...navItems.map((item) =>
            el(
              "a",
              {
                className: `nav-item ${currentPath === item.href ? "active" : ""}`,
                href: item.href,
              },
              [
                item.icon,
                item.badge > 0 ? el("span", { className: "nav-badge", textContent: String(item.badge) }) : null,
                el("span", { className: "nav-label", textContent: item.label }),
              ]
            )
          ),
          moreBtn,
        ]
      ),
      el("button", {
        className: "post-cta-btn",
        textContent: "Post",
        onClick: () => {
          openModal(
            "Compose",
            createComposeBox({
              onSuccess: () => closeModal(),
            })
          );
        },
      }),
    ]),
    el(
      "button",
      {
        className: "account-pill",
        onClick: (e) => {
          e.stopPropagation();
          openDropdown(e.currentTarget, [
            {
              label: `Log out @${user?.handle || ""}`,
              danger: true,
              onClick: async () => {
                await AuthService.logout();
                onLogout();
              },
            },
          ]);
        },
      },
      [
        createAvatar(user?.display_name || "X", user?.handle || "x"),
        el("div", { className: "account-pill-meta" }, [
          el("div", { className: "account-pill-name", textContent: user?.display_name || "" }),
          el("div", { className: "account-pill-handle", textContent: `@${user?.handle || ""}` }),
        ]),
        el("span", { className: "account-pill-more", textContent: "•••" }),
      ]
    ),
  ]);

  return sidebar;
}

export function createMobileBottomNav(currentPath) {
  return el("nav", { className: "mobile-bottom-nav", "aria-label": "Mobile navigation" }, [
    el("a", { href: "#/home", "aria-label": "Home" }, [Icons.home(currentPath === "#/home")]),
    el("a", { href: "#/explore", "aria-label": "Explore" }, [Icons.explore()]),
    el("a", { href: "#/notifications", "aria-label": "Notifications" }, [
      Icons.notifications(currentPath === "#/notifications"),
    ]),
    el("a", { href: "#/messages", "aria-label": "Messages" }, [Icons.messages(currentPath === "#/messages")]),
  ]);
}
