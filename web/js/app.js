import { createLeftSidebar, createMobileBottomNav } from "./components/sidebar.js";
import { createRightSidebar } from "./components/right-sidebar.js";
import { setUnauthorizedHandler } from "./core/api-client.js";
import { WsClient } from "./core/websocket.js";
import { renderAuthPage } from "./pages/authentication.js";
import { renderBookmarksPage } from "./pages/bookmarks.js";
import { renderExplorePage } from "./pages/explore.js";
import { renderHomePage } from "./pages/home.js";
import { renderMessagesPage } from "./pages/messages.js";
import { renderNotificationsPage } from "./pages/notifications.js";
import { renderProfilePage } from "./pages/profile.js";
import { renderSettingsPage } from "./pages/settings.js";
import { renderTweetDetailPage } from "./pages/tweet-detail.js";
import { parseRoute } from "./router.js";
import { AuthService } from "./services/auth-service.js";
import { State } from "./state.js";
import { clearEl, el } from "./utils/dom.js";

const root = document.getElementById("app-root");

const ws = new WsClient({
  onEvent: (msg) => State.handleWsEvent(msg),
  onStatusChange: (status) => {
    State.wsStatus = status;
  },
  onReconnected: () => {
    if (State.user) {
      State.refreshFeeds();
      State.refreshNotifications();
    }
  },
  onAuthFailed: () => handleLogoutCleanup(),
});

function handleLogoutCleanup() {
  ws.disconnect();
  State.clearSessionData();
  render();
}

setUnauthorizedHandler(() => {
  if (State.user) {
    handleLogoutCleanup();
  }
});

function navigate(hash) {
  if (window.location.hash === hash) {
    render();
  } else {
    window.location.hash = hash;
  }
}

async function onAuthenticated() {
  ws.connect();
  await State.loadInitialData();
  if (!window.location.hash || window.location.hash === "#/auth") {
    window.location.hash = "#/home";
  } else {
    render();
  }
}

function render() {
  clearEl(root);
  if (!State.user) {
    root.appendChild(renderAuthPage(onAuthenticated));
    return;
  }

  const hash = window.location.hash || "#/home";
  const route = parseRoute(hash);

  const shell = el("div", { className: "app-shell" });
  shell.appendChild(createLeftSidebar(hash.split("?")[0], navigate, handleLogoutCleanup));

  if (route.name === "messages") {
    shell.appendChild(renderMessagesPage());
  } else {
    const center = el("main", { className: "center-column" });
    switch (route.name) {
      case "explore":
        center.appendChild(renderExplorePage(route.param, navigate));
        break;
      case "notifications":
        center.appendChild(renderNotificationsPage(navigate));
        break;
      case "bookmarks":
        center.appendChild(renderBookmarksPage(navigate));
        break;
      case "profile":
        center.appendChild(renderProfilePage(route.param || State.user.handle, navigate));
        break;
      case "tweet":
        center.appendChild(renderTweetDetailPage(route.param, navigate));
        break;
      case "settings":
        center.appendChild(renderSettingsPage(handleLogoutCleanup));
        break;
      default:
        center.appendChild(renderHomePage(navigate));
        break;
    }
    shell.appendChild(center);
    shell.appendChild(createRightSidebar(navigate));
  }

  shell.appendChild(createMobileBottomNav(hash.split("?")[0]));
  root.appendChild(shell);
}

State.setTheme(State.theme);
State.subscribe(() => render());
window.addEventListener("hashchange", render);

(async () => {
  const user = await AuthService.restoreSession();
  if (user) {
    State.setUser(user);
    await onAuthenticated();
  } else {
    render();
  }
})();
